#include "includes.hpp"

static constexpr char IME_MODULE[] = "libSceImeDialog.sprx";
static constexpr char SYSMODULE_MODULE[] = "libSceSysmodule.sprx";
static constexpr size_t TITLE_CHARS = 64;
static constexpr unsigned POLL_US = 16 * 1000;
static constexpr int KEYBOARD_USER = 0xFE;

static wchar_t g_text[KEYBOARD_TEXT_MAX];
static wchar_t g_title[TITLE_CHARS];
static volatile int g_opened = 0;

static void widen(const char* in, wchar_t* out, size_t size)
{
    size_t i = 0;

    for (; in && in[i] && i < size - 1; ++i)
        out[i] = (wchar_t)(unsigned char)in[i];

    out[i] = 0;
}

static void narrow(const wchar_t* in, char* out, size_t size)
{
    size_t i = 0;

    for (; in[i] && i < size - 1; ++i)
        out[i] = in[i] > 0 && in[i] < 127 ? (char)in[i] : '?';

    out[i] = 0;
}

static bool dialog_available()
{
    if (module_loaded(IME_MODULE))
        return true;

    return module_loaded(SYSMODULE_MODULE) && sceSysmoduleLoadModule(SCE_SYSMODULE_IME_DIALOG) >= 0 && module_loaded(IME_MODULE);
}

bool keyboard_opened()
{
    return g_opened != 0;
}

static bool run_dialog(const char* title, const char* initial, char* out, size_t size, const volatile int* cancel, keyboard_kind kind)
{
    if (!dialog_available())
    {
        log_warning("keyboard", "the IME dialog is not loaded in this game");
        return false;
    }

    widen(initial, g_text, KEYBOARD_TEXT_MAX);
    widen(title, g_title, TITLE_CHARS);

    SceImeDialogParam param;

    sceImeDialogParamInit(&param);

    param.userId = KEYBOARD_USER;
    param.type = SCE_IME_TYPE_DEFAULT;
    param.supportedLanguages = 0;
    param.enterLabel = SCE_IME_ENTER_LABEL_DEFAULT;
    param.inputMethod = SCE_IME_INPUT_METHOD_DEFAULT;
    param.maxTextLength = KEYBOARD_TEXT_MAX - 1;
    param.inputTextBuffer = g_text;
    param.title = g_title;

    if (kind != keyboard_kind::Text)
        param.option = SCE_IME_OPTION_NO_AUTO_CAPITALIZATION | SCE_IME_OPTION_NO_LEARNING | (kind == keyboard_kind::Password ? SCE_IME_OPTION_PASSWORD : 0);

    if (sceImeDialogInit(&param, nullptr) < 0)
    {
        log_warning("keyboard", "the IME dialog would not open");
        return false;
    }

    bool aborted = false;
    bool typed = false;

    for (;;)
    {
        const SceImeDialogStatus status = sceImeDialogGetStatus();

        if (status == SCE_IME_DIALOG_STATUS_FINISHED)
        {
            SceImeDialogResult result;

            memset(&result, 0, sizeof(result));
            sceImeDialogGetResult(&result);

            typed = !aborted && result.endstatus == SCE_IME_DIALOG_END_STATUS_OK;

            if (typed)
                narrow(g_text, out, size);

            break;
        }

        if (status == SCE_IME_DIALOG_STATUS_NONE)
            break;

        if (!aborted && cancel && *cancel)
        {
            aborted = true;
            sceImeDialogAbort();
        }

        sceKernelUsleep(POLL_US);
    }

    sceImeDialogTerm();
    secure_zero(g_text, sizeof(g_text));

    return typed;
}

bool keyboard_open(const char* title, const char* initial, char* out, size_t size, const volatile int* cancel, keyboard_kind kind)
{
    if (!out || !size)
        return false;

    out[0] = 0;

    if (__sync_lock_test_and_set(&g_opened, 1))
        return false;

    const bool typed = run_dialog(title, initial, out, size, cancel, kind);

    __sync_lock_release(&g_opened);

    return typed;
}
