#include "SHARED/gsc/compiler.hpp"
#include "SHARED/gsc/compile.hpp"
#include "SHARED/memory/arena.hpp"

static void report(char* error, size_t size, const char* name, const std::vector<ScriptError>& errors)
{
    if (!error || !size || errors.empty())
        return;

    const ScriptError& first = errors.front();

    if (errors.size() > 1)
        snprintf(error, size, "%s:%d:%d %s (and %zu more)", name, first.line, first.column, first.message.c_str(), errors.size() - 1);
    else
        snprintf(error, size, "%s:%d:%d %s", name, first.line, first.column, first.message.c_str());
}

static void report_text(char* error, size_t size, const char* name, const char* text)
{
    if (error && size)
        snprintf(error, size, "%s: %s", name, text);
}

static const char* platform_name(Platform platform)
{
    for (const PlatformAlias& alias : g_platforms)
    {
        if (alias.platform == platform)
            return alias.name;
    }

    return "";
}

static uint8_t* copy_out(const std::vector<uint8_t>& bytes)
{
    uint8_t* const copy = (uint8_t*)codx_malloc(bytes.size() + 1);

    if (!copy)
        return nullptr;

    if (!bytes.empty())
        memcpy(copy, bytes.data(), bytes.size());

    copy[bytes.size()] = 0;
    return copy;
}

static gsc_read_text_t g_text_reader = nullptr;
static gsc_read_binary_t g_binary_reader = nullptr;

static bool read_text(const char* path, std::string& text)
{
    char* data = nullptr;
    size_t size = 0;

    if (!g_text_reader || !g_text_reader(path, &data, &size) || !data)
        return false;

    text.assign(data, size);
    codx_free(data);
    return true;
}

static bool read_binary(const std::string& name, Binary& binary)
{
    gsc_output_t out = {};

    if (!g_binary_reader || !g_binary_reader(name.c_str(), &out) || !out.bytecode || !out.stack)
    {
        gsc_output_free(&out);
        return false;
    }

    binary.bytes.assign(out.bytecode, out.bytecode + out.bytecode_size);
    binary.stack.assign(out.stack, out.stack + out.stack_size);
    gsc_output_free(&out);
    return true;
}

bool gsc_ready()
{
    return GscActiveTitle() != nullptr;
}

void gsc_set_readers(gsc_read_text_t text, gsc_read_binary_t binary)
{
    g_text_reader = text;
    g_binary_reader = binary;
    g_gscReadText = text ? read_text : nullptr;
    g_gscReadBinary = binary ? read_binary : nullptr;
}

bool gsc_unpack(const uint8_t* data, size_t size, gsc_output_t* out)
{
    if (!data || !out)
        return false;

    memset(out, 0, sizeof(*out));

    try
    {
        const std::vector<uint8_t> packed(data, data + size);
        Binary binary;

        if (!UnpackScript(packed, binary))
            return false;

        out->bytecode = copy_out(binary.bytes);
        out->stack = copy_out(binary.stack);

        if (!out->bytecode || !out->stack)
        {
            gsc_output_free(out);
            return false;
        }

        out->bytecode_size = binary.bytes.size();
        out->stack_size = binary.stack.size();
        return true;
    }
    catch (...)
    {
        gsc_output_free(out);
    }

    return false;
}

bool gsc_zlib_pack(const uint8_t* data, size_t size, uint8_t** out, size_t* out_size)
{
    if (!out || !out_size || (!data && size))
        return false;

    try
    {
        const std::vector<uint8_t> packed = ZlibPack(std::vector<uint8_t>(data, data + size));

        *out = copy_out(packed);
        *out_size = packed.size();
        return *out != nullptr;
    }
    catch (...)
    {
    }

    return false;
}

bool gsc_zlib_unpack(const uint8_t* data, size_t size, size_t expected, uint8_t** out)
{
    if (!data || !out)
        return false;

    try
    {
        std::vector<uint8_t> plain;

        if (!ZlibUnpack(data, size, plain) || plain.size() != expected)
            return false;

        *out = copy_out(plain);
        return *out != nullptr;
    }
    catch (...)
    {
    }

    return false;
}

bool gsc_compile(const char* name, const char* source, size_t length, gsc_output_t* out, char* error, size_t error_size)
{
    const char* const shown = name && name[0] ? name : "script";

    if (error && error_size)
        error[0] = 0;

    if (!out || !source)
    {
        report_text(error, error_size, shown, "nothing to compile");
        return false;
    }

    memset(out, 0, sizeof(*out));

    const GscTitle* const title = GscActiveTitle();

    if (!title)
    {
        report_text(error, error_size, shown, "no game registered its script tables");
        return false;
    }

    try
    {
        g_mode = title->mode;

        const std::vector<std::string> symbols = { g_titles[(size_t)title->title].tag, platform_name(title->platform), title->mode == Mode::SP ? "SP" : "MP" };
        const Ast ast = ParseScript(std::string_view(source, length), symbols);

        if (!ast.errors.empty())
        {
            report(error, error_size, shown, ast.errors);
            return false;
        }

        const Code code = Emit(ast, title->title, title->platform);
        std::vector<ScriptError> errors = code.errors;
        Binary binary;

        if (errors.empty())
            binary = Write(code, title->title, title->platform, shown, errors);

        if (!errors.empty())
        {
            report(error, error_size, shown, errors);
            return false;
        }

        out->bytecode = copy_out(binary.bytes);
        out->stack = copy_out(binary.stack);

        if (!out->bytecode || !out->stack)
        {
            gsc_output_free(out);
            report_text(error, error_size, shown, "out of memory for the compiled script");
            return false;
        }

        out->bytecode_size = binary.bytes.size();
        out->stack_size = binary.stack.size();
        out->functions = (int)code.functions.size();
        return true;
    }
    catch (const std::exception& failure)
    {
        gsc_output_free(out);
        report_text(error, error_size, shown, failure.what());
    }
    catch (...)
    {
        gsc_output_free(out);
        report_text(error, error_size, shown, "the compiler stopped with an unknown error");
    }

    return false;
}

void gsc_output_free(gsc_output_t* out)
{
    if (!out)
        return;

    codx_free(out->bytecode);
    codx_free(out->stack);
    memset(out, 0, sizeof(*out));
}
