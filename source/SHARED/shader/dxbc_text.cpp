#include "SHARED/shader/dxbc.hpp"

#include <stdio.h>
#include <string.h>

struct text_t
{
    char*  out;
    size_t size;
    size_t used;
};

static void put(text_t* text, const char* value)
{
    const size_t length = strlen(value);

    if (text->size && text->used < text->size - 1)
    {
        const size_t room = text->size - 1 - text->used;
        const size_t now = length < room ? length : room;

        memcpy(text->out + text->used, value, now);
        text->out[text->used + now] = 0;
    }

    text->used += length;
}

static void putf_u64(text_t* text, uint64_t value)
{
    char buffer[24];

    snprintf(buffer, sizeof(buffer), "%llu", (unsigned long long)value);
    put(text, buffer);
}

static void putf_hex(text_t* text, uint32_t value)
{
    char buffer[16];

    snprintf(buffer, sizeof(buffer), "0x%08x", value);
    put(text, buffer);
}

static void putf_int(text_t* text, int value)
{
    char buffer[16];

    snprintf(buffer, sizeof(buffer), "%d", value);
    put(text, buffer);
}

static const char* const COMPONENTS = "xyzw";

static const char* const DIMENSIONS[] = {
    "unknown", "buffer", "texture1d", "texture2d", "texture2dms", "texture3d", "texturecube", "texture1darray", "texture2darray",
    "texture2dmsarray", "texturecubearray", "raw_buffer", "structured_buffer",
};

static const char* const RETURN_TYPES[] = {
    "?", "unorm", "snorm", "sint", "uint", "float", "mixed", "double", "continued", "unused",
};

static const char* const INTERPOLATIONS[] = {
    "undefined", "constant", "linear", "linear centroid", "linear noperspective", "linear noperspective centroid", "linear sample",
    "linear noperspective sample",
};

static const char* primitive_name(uint32_t value)
{
    switch (value)
    {
    case 1:
        return "point";
    case 2:
        return "line";
    case 3:
        return "triangle";
    case 6:
        return "lineadj";
    case 7:
        return "triangleadj";
    default:
        return value >= 8 && value < 40 ? "patch" : "undefined";
    }
}

static const char* topology_name(uint32_t value)
{
    switch (value)
    {
    case 1:
        return "pointlist";
    case 2:
        return "linelist";
    case 3:
        return "linestrip";
    case 4:
        return "trianglelist";
    case 5:
        return "trianglestrip";
    case 10:
        return "linelist_adj";
    case 11:
        return "linestrip_adj";
    case 12:
        return "trianglelist_adj";
    case 13:
        return "trianglestrip_adj";
    default:
        return "undefined";
    }
}

static const char* dimension_name(uint32_t value)
{
    return value < sizeof(DIMENSIONS) / sizeof(DIMENSIONS[0]) ? DIMENSIONS[value] : "?";
}

static const char* return_name(uint32_t value)
{
    return value < sizeof(RETURN_TYPES) / sizeof(RETURN_TYPES[0]) ? RETURN_TYPES[value] : "?";
}

static const char* system_value_name(uint32_t value)
{
    switch (value)
    {
    case DXBC_SV_POSITION:
        return "position";
    case DXBC_SV_CLIP_DISTANCE:
        return "clip_distance";
    case DXBC_SV_CULL_DISTANCE:
        return "cull_distance";
    case DXBC_SV_RENDER_TARGET_ARRAY_INDEX:
        return "rendertarget_array_index";
    case DXBC_SV_VIEWPORT_ARRAY_INDEX:
        return "viewport_array_index";
    case DXBC_SV_VERTEX_ID:
        return "vertex_id";
    case DXBC_SV_PRIMITIVE_ID:
        return "primitive_id";
    case DXBC_SV_INSTANCE_ID:
        return "instance_id";
    case DXBC_SV_IS_FRONT_FACE:
        return "is_front_face";
    case DXBC_SV_SAMPLE_INDEX:
        return "sampleIndex";
    case 11:
        return "finalQuadUeq0EdgeTessFactor";
    case 12:
        return "finalQuadVeq0EdgeTessFactor";
    case 13:
        return "finalQuadUeq1EdgeTessFactor";
    case 14:
        return "finalQuadVeq1EdgeTessFactor";
    case 15:
        return "finalQuadUInsideTessFactor";
    case 16:
        return "finalQuadVInsideTessFactor";
    case 17:
        return "finalTriUeq0EdgeTessFactor";
    case 18:
        return "finalTriVeq0EdgeTessFactor";
    case 19:
        return "finalTriWeq0EdgeTessFactor";
    case 20:
        return "finalTriInsideTessFactor";
    case 21:
        return "finalLineDetailTessFactor";
    case 22:
        return "finalLineDensityTessFactor";
    default:
        return "system_value";
    }
}

static void format_operand(text_t* text, const dxbc_program_t* program, const dxbc_operand_t* operand);

static void format_index(text_t* text, const dxbc_program_t* program, const dxbc_operand_t* operand, uint32_t dimension)
{
    const uint32_t relative = operand->relative[dimension];
    const bool all = (operand->type == DXBC_OPERAND_INPUT && operand->dimension >= 2) || operand->type == DXBC_OPERAND_INPUT_CONTROL_POINT || operand->type == DXBC_OPERAND_OUTPUT_CONTROL_POINT;
    const bool bracket = all || dimension > 0 || relative != DXBC_INDEX_NONE || operand->type == DXBC_OPERAND_IMMEDIATE_CONSTANT_BUFFER;

    if (bracket)
        put(text, "[");

    if (relative != DXBC_INDEX_NONE && relative < program->relative_count)
    {
        format_operand(text, program, &program->relatives[relative]);
        put(text, " + ");
    }

    putf_u64(text, operand->index[dimension]);

    if (bracket)
        put(text, "]");
}

static void format_selection(text_t* text, const dxbc_operand_t* operand)
{
    char letters[6];
    size_t count = 0;

    if (operand->components != 4)
        return;

    letters[count++] = '.';

    if (operand->selection == DXBC_SELECT_MASK)
    {
        for (uint32_t c = 0; c < 4; ++c)
            if (operand->mask & (1u << c))
                letters[count++] = COMPONENTS[c];
    }
    else if (operand->selection == DXBC_SELECT_SWIZZLE)
    {
        for (uint32_t c = 0; c < 4; ++c)
            letters[count++] = COMPONENTS[operand->swizzle[c] & 3];
    }
    else
    {
        letters[count++] = COMPONENTS[operand->swizzle[0] & 3];
    }

    letters[count] = 0;

    if (count > 1)
        put(text, letters);
}

static void format_operand(text_t* text, const dxbc_program_t* program, const dxbc_operand_t* operand)
{
    if (operand->modifier == DXBC_MODIFIER_NEG || operand->modifier == DXBC_MODIFIER_ABS_NEG)
        put(text, "-");

    if (operand->modifier == DXBC_MODIFIER_ABS || operand->modifier == DXBC_MODIFIER_ABS_NEG)
        put(text, "|");

    if (operand->type == DXBC_OPERAND_IMMEDIATE32 || operand->type == DXBC_OPERAND_IMMEDIATE64)
    {
        if (operand->type == DXBC_OPERAND_IMMEDIATE32)
        {
            put(text, "l(");

            for (uint32_t i = 0; i < operand->value_count; ++i)
            {
                if (i)
                    put(text, ", ");

                putf_hex(text, operand->values[i]);
            }
        }
        else
        {
            put(text, "d(");

            for (uint32_t i = 0; i + 1 < operand->value_count; i += 2)
            {
                char buffer[24];

                snprintf(buffer, sizeof(buffer), "0x%08x%08x", operand->values[i + 1], operand->values[i]);

                if (i)
                    put(text, ", ");

                put(text, buffer);
            }
        }

        put(text, ")");
    }
    else
    {
        put(text, dxbc_operand_prefix(operand->type));

        for (uint32_t d = 0; d < operand->dimension; ++d)
            format_index(text, program, operand, d);

        format_selection(text, operand);
    }

    if (operand->modifier == DXBC_MODIFIER_ABS || operand->modifier == DXBC_MODIFIER_ABS_NEG)
        put(text, "|");

    if (operand->min_precision)
    {
        static const char* const PRECISIONS[] = { "", "min16f", "min2_8f", "?", "min16i", "min16u", "?", "?" };

        put(text, " {");
        put(text, PRECISIONS[operand->min_precision & 7]);
        put(text, "}");
    }
}

static void format_return_types(text_t* text, const uint8_t types[4])
{
    put(text, "(");

    for (uint32_t c = 0; c < 4; ++c)
    {
        if (c)
            put(text, ",");

        put(text, return_name(types[c]));
    }

    put(text, ")");
}

static void format_global_flags(text_t* text, uint32_t flags)
{
    static const char* const NAMES[] = {
        "refactoringAllowed", "enableDoublePrecisionFloatOps", "forceEarlyDepthStencil", "enableRawAndStructuredBuffers",
        "skipOptimization", "enableMinimumPrecision", "enable11_1DoubleExtensions", "enable11_1ShaderExtensions",
    };
    bool first = true;

    for (uint32_t bit = 0; bit < 8; ++bit)
    {
        if (!(flags & (1u << bit)))
            continue;

        if (!first)
            put(text, " | ");

        put(text, NAMES[bit]);
        first = false;
    }
}

static void format_operands(text_t* text, const dxbc_program_t* program, const dxbc_instruction_t* instruction, uint32_t first)
{
    for (uint32_t i = first; i < instruction->operand_count; ++i)
    {
        put(text, i > first ? ", " : " ");
        format_operand(text, program, dxbc_instruction_operand(program, instruction, i));
    }
}

static void format_declaration(text_t* text, const dxbc_program_t* program, const dxbc_instruction_t* instruction)
{
    const dxbc_operand_t* const operand = dxbc_instruction_operand(program, instruction, 0);
    const uint32_t controls = instruction->controls;

    switch (instruction->opcode)
    {
    case DXBC_OP_DCL_GLOBAL_FLAGS:
        put(text, "dcl_globalFlags ");
        format_global_flags(text, controls);
        return;
    case DXBC_OP_DCL_CONSTANT_BUFFER:
        put(text, "dcl_constantbuffer CB");

        if (operand && operand->dimension >= 2)
        {
            putf_u64(text, operand->index[0]);
            put(text, "[");
            putf_u64(text, operand->index[1]);
            put(text, "]");
        }

        put(text, (controls & 1) ? ", dynamicIndexed" : ", immediateIndexed");
        return;
    case DXBC_OP_DCL_SAMPLER:
        put(text, "dcl_sampler");
        format_operands(text, program, instruction, 0);
        put(text, (controls & 0xF) == 1 ? ", mode_comparison" : ((controls & 0xF) == 2 ? ", mode_mono" : ", mode_default"));
        return;
    case DXBC_OP_DCL_RESOURCE:
    {
        uint8_t types[4];

        for (uint32_t c = 0; c < 4; ++c)
            types[c] = (uint8_t)((instruction->extra[0] >> (4 * c)) & 0xF);

        put(text, "dcl_resource_");
        put(text, dimension_name(controls & 0x1F));

        if (((controls & 0x1F) == DXBC_RESOURCE_TEXTURE2DMS || (controls & 0x1F) == DXBC_RESOURCE_TEXTURE2DMSARRAY) && ((controls >> 5) & 0x7F))
        {
            put(text, "(");
            putf_u64(text, (controls >> 5) & 0x7F);
            put(text, ")");
        }

        put(text, " ");
        format_return_types(text, types);
        format_operands(text, program, instruction, 0);
        return;
    }
    case DXBC_OP_DCL_UAV_TYPED:
    {
        uint8_t types[4];

        for (uint32_t c = 0; c < 4; ++c)
            types[c] = (uint8_t)((instruction->extra[0] >> (4 * c)) & 0xF);

        put(text, "dcl_uav_typed_");
        put(text, dimension_name(controls & 0x1F));
        put(text, " ");
        format_return_types(text, types);
        format_operands(text, program, instruction, 0);
        return;
    }
    case DXBC_OP_DCL_INPUT_PS:
    case DXBC_OP_DCL_INPUT_PS_SGV:
    case DXBC_OP_DCL_INPUT_PS_SIV:
        put(text, dxbc_opcode_name(instruction->opcode));
        put(text, " ");
        put(text, INTERPOLATIONS[controls & 7]);
        format_operands(text, program, instruction, 0);

        if (instruction->opcode != DXBC_OP_DCL_INPUT_PS)
        {
            put(text, ", ");
            put(text, system_value_name(instruction->extra[0]));
        }
        return;
    case DXBC_OP_DCL_INPUT_SGV:
    case DXBC_OP_DCL_INPUT_SIV:
    case DXBC_OP_DCL_OUTPUT_SGV:
    case DXBC_OP_DCL_OUTPUT_SIV:
        put(text, dxbc_opcode_name(instruction->opcode));
        format_operands(text, program, instruction, 0);
        put(text, ", ");
        put(text, system_value_name(instruction->extra[0]));
        return;
    case DXBC_OP_DCL_GS_INPUT_PRIMITIVE:
        put(text, "dcl_inputprimitive ");
        put(text, primitive_name(controls & 0x3F));
        return;
    case DXBC_OP_DCL_GS_OUTPUT_TOPOLOGY:
        put(text, "dcl_outputtopology ");
        put(text, topology_name(controls & 0x7F));
        return;
    case DXBC_OP_DCL_INPUT_CONTROL_POINT_COUNT:
    case DXBC_OP_DCL_OUTPUT_CONTROL_POINT_COUNT:
        put(text, dxbc_opcode_name(instruction->opcode));
        put(text, " ");
        putf_u64(text, controls & 0x3F);
        return;
    case DXBC_OP_DCL_TESS_DOMAIN:
    {
        static const char* const NAMES[] = { "domain_undefined", "domain_isoline", "domain_tri", "domain_quad" };

        put(text, "dcl_tessellator_domain ");
        put(text, NAMES[controls & 3]);
        return;
    }
    case DXBC_OP_DCL_TESS_PARTITIONING:
    {
        static const char* const NAMES[] = { "partitioning_undefined", "partitioning_integer", "partitioning_pow2", "partitioning_fractional_odd", "partitioning_fractional_even", "?", "?", "?" };

        put(text, "dcl_tessellator_partitioning ");
        put(text, NAMES[controls & 7]);
        return;
    }
    case DXBC_OP_DCL_TESS_OUTPUT_PRIMITIVE:
    {
        static const char* const NAMES[] = { "output_undefined", "output_point", "output_line", "output_triangle_cw", "output_triangle_ccw", "?", "?", "?" };

        put(text, "dcl_tessellator_output_primitive ");
        put(text, NAMES[controls & 7]);
        return;
    }
    case DXBC_OP_DCL_HS_MAX_TESSFACTOR:
        put(text, "dcl_hs_max_tessfactor l(");
        putf_hex(text, instruction->extra[0]);
        put(text, ")");
        return;
    case DXBC_OP_DCL_INDEX_RANGE:
        put(text, "dcl_indexrange");
        format_operands(text, program, instruction, 0);
        put(text, " ");
        putf_u64(text, instruction->extra[0]);
        return;
    case DXBC_OP_DCL_INDEXABLE_TEMP:
        put(text, "dcl_indexableTemp x");
        putf_u64(text, instruction->extra[0]);
        put(text, "[");
        putf_u64(text, instruction->extra[1]);
        put(text, "], ");
        putf_u64(text, instruction->extra[2]);
        return;
    case DXBC_OP_CUSTOMDATA:
        if (instruction->controls == 3)
        {
            put(text, "dcl_immediateConstantBuffer {");

            for (uint32_t i = 0; i < instruction->data_count; ++i)
            {
                put(text, i % 4 == 0 ? (i ? "}, {" : " {") : ", ");
                putf_hex(text, instruction->data[i]);
            }

            put(text, instruction->data_count ? "} }" : " }");
        }
        else
        {
            put(text, "customdata ");
            putf_u64(text, instruction->controls);
        }
        return;
    default:
        break;
    }

    put(text, dxbc_opcode_name(instruction->opcode));
    format_operands(text, program, instruction, 0);

    for (uint32_t i = 0; i < instruction->extra_count; ++i)
    {
        put(text, instruction->operand_count || i ? ", " : " ");
        putf_u64(text, instruction->extra[i]);
    }

    if (instruction->data_count)
    {
        put(text, " data ");
        putf_u64(text, instruction->data_count);
    }
}

size_t dxbc_format_operand(const dxbc_program_t* program, const dxbc_operand_t* operand, char* out, size_t size)
{
    text_t text = { out, size, 0 };

    if (size)
        out[0] = 0;

    format_operand(&text, program, operand);

    return text.used;
}

size_t dxbc_format_instruction(const dxbc_program_t* program, const dxbc_instruction_t* instruction, char* out, size_t size)
{
    text_t text = { out, size, 0 };
    const dxbc_opcode_info_t* const info = dxbc_opcode_info(instruction->opcode);

    if (size)
        out[0] = 0;

    if (!info)
    {
        put(&text, "unknown");
        return text.used;
    }

    if (info->declaration)
    {
        format_declaration(&text, program, instruction);
        return text.used;
    }

    put(&text, info->name);

    if (instruction->opcode == DXBC_OP_SYNC)
    {
        if (instruction->controls & 8)
            put(&text, "_uglobal");

        if (instruction->controls & 4)
            put(&text, "_ugroup");

        if (instruction->controls & 2)
            put(&text, "_g");

        if (instruction->controls & 1)
            put(&text, "_t");
    }

    if (instruction->saturate)
        put(&text, "_sat");

    if (info->conditional)
        put(&text, instruction->test_nonzero ? "_nz" : "_z");

    if (instruction->has_offsets)
        put(&text, "_aoffimmi");

    if (instruction->has_resource_dimension)
        put(&text, "_indexable");

    if (instruction->has_offsets)
    {
        put(&text, "(");
        putf_int(&text, instruction->offsets[0]);
        put(&text, ",");
        putf_int(&text, instruction->offsets[1]);
        put(&text, ",");
        putf_int(&text, instruction->offsets[2]);
        put(&text, ")");
    }

    if (instruction->has_resource_dimension)
    {
        put(&text, "(");
        put(&text, dimension_name(instruction->resource_dimension));

        if (instruction->resource_stride)
        {
            put(&text, ", stride=");
            putf_u64(&text, instruction->resource_stride);
        }

        put(&text, ")");
    }

    if (instruction->has_return_type)
        format_return_types(&text, instruction->return_type);

    if (instruction->opcode == DXBC_OP_RESINFO)
        put(&text, (instruction->controls & 3) == 2 ? "_uint" : ((instruction->controls & 3) == 1 ? "_rcpFloat" : ""));

    if (instruction->opcode == DXBC_OP_SAMPLE_INFO && (instruction->controls & 1))
        put(&text, "_uint");

    format_operands(&text, program, instruction, 0);

    for (uint32_t i = 0; i < instruction->extra_count; ++i)
    {
        put(&text, instruction->operand_count || i ? ", " : " ");
        putf_u64(&text, instruction->extra[i]);
    }

    return text.used;
}
