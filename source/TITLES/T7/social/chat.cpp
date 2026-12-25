#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/chat.hpp"

static constexpr char TOKEN_MARK = 0x14;
static constexpr char ARGUMENT_MARK = 0x15;
static constexpr char CHAT_KEY[] = "GAME_CHAT_MESSAGE";
static constexpr size_t FIELD_MAX = 96;
static constexpr size_t TEXT_MAX = 400;

static void copy_until(const char* from, const char* to, char* out, size_t size)
{
    size_t used = 0;

    for (const char* p = from; p < to && *p && used + 1 < size; ++p)
        out[used++] = *p;

    out[used] = 0;
}

struct word_t
{
    const char* key;
    const char* text;
};

static const word_t STATES[] = {
    { "GAME_PLAYING", "Playing" },
    { "GAME_DEAD", "Dead" },
    { "GAME_SPECTATOR", "Spectator" },
};

static const word_t CHANNELS[] = {
    { "EXE_ALL", "All" },
    { "EXE_SV_INFO_TEAM", "Team" },
};

static const char* translate(const word_t* words, size_t count, const char* key)
{
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(words[i].key, key))
            return words[i].text;

    return key;
}

static void clean_copy(const char* raw, char* out, size_t size)
{
    size_t used = 0;

    for (size_t i = 0; raw[i] && used + 1 < size; ++i)
        out[used++] = (uint8_t)raw[i] < 0x20 ? ' ' : raw[i];

    out[used] = 0;
}

static constexpr size_t CLIENT_STRIDE = 1669696;
static constexpr size_t TABLE_POINTER = 64;
static constexpr size_t TABLE_CAPACITY = 72;
static constexpr size_t TABLE_COUNT = 46644;
static constexpr size_t TABLE_OFFSET = 46672;
static constexpr size_t ENTRY_STRIDE = 824;
static constexpr size_t ENTRY_NAME = 44;
static constexpr size_t ENTRY_NAME_MAX = 40;
static constexpr size_t ENTRY_CLAN = 0x25C;
static constexpr size_t ENTRY_CLAN_MAX = 4;
static constexpr size_t ENTRY_ID_FIRST = 8;
static constexpr size_t ENTRY_ID_LAST = 40;
static constexpr unsigned long long SMALL_ID_MAX = 64;
static constexpr unsigned long long NO_SENDER_32 = 0xFFFFFFFFull;
static constexpr unsigned long long NO_SENDER_64 = 0xFFFFFFFFFFFFFFFFull;

static const uint8_t* table_entry(int32_t index, int32_t* count)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int32_t local = t7_join_local_client();
    const int32_t locals = *(const int32_t*)(base + t7_addr::client::maxLocalClients);
    const uintptr_t actives = *(const uintptr_t*)(base + t7_addr::client::clientActives);

    if (local < 0 || local >= locals || !actives)
        return nullptr;

    const uintptr_t state = actives + (size_t)local * CLIENT_STRIDE;

    if (!readable(state + TABLE_POINTER, sizeof(uintptr_t)) || !readable(state + TABLE_COUNT, 2 * sizeof(int32_t)) || !readable(state + TABLE_CAPACITY, sizeof(int32_t)))
        return nullptr;

    const uintptr_t table = *(const uintptr_t*)(state + TABLE_POINTER);
    const int32_t capacity = *(const int32_t*)(state + TABLE_CAPACITY);
    const int32_t used = *(const int32_t*)(state + TABLE_COUNT);
    const int32_t offset = *(const int32_t*)(state + TABLE_OFFSET);

    if (!table || capacity <= 0 || capacity > 4096 || used <= 0 || used > capacity || offset < 0)
        return nullptr;

    *count = used;

    if (index < 0 || index >= used)
        return nullptr;

    const uintptr_t entry = table + ENTRY_STRIDE * (size_t)((offset + index) % capacity);

    return readable(entry, ENTRY_STRIDE) ? (const uint8_t*)entry : nullptr;
}

static void copy_name(const uint8_t* entry, char* out, size_t size)
{
    size_t used = 0;

    for (; used < ENTRY_NAME_MAX && used + 1 < size && entry[ENTRY_NAME + used]; ++used)
        out[used] = (char)entry[ENTRY_NAME + used];

    out[used] = 0;
}

static void copy_clan(const uint8_t* entry, char* out, size_t size)
{
    size_t used = 0;

    for (; used < ENTRY_CLAN_MAX && used + 1 < size && entry[ENTRY_CLAN + used]; ++used)
        out[used] = (char)entry[ENTRY_CLAN + used];

    out[used] = 0;
}

static bool find_sender(unsigned long long sender, char* out, size_t size, char* clan, size_t clan_size)
{
    int32_t count = 0;

    clan[0] = 0;
    table_entry(0, &count);

    for (int32_t i = 0; i < count; ++i)
    {
        const uint8_t* const entry = table_entry(i, &count);

        if (!entry)
            continue;

        for (size_t at = ENTRY_ID_FIRST; at + sizeof(unsigned long long) <= ENTRY_ID_LAST; at += sizeof(unsigned long long))
        {
            unsigned long long value = 0;

            memcpy(&value, entry + at, sizeof(value));

            if (value == sender && sender > SMALL_ID_MAX)
            {
                copy_name(entry, out, size);
                copy_clan(entry, clan, clan_size);

                return out[0] != 0;
            }
        }
    }

    if (sender >= 1 && sender <= SMALL_ID_MAX)
    {
        for (int32_t i = 0; i < count; ++i)
        {
            const uint8_t* const entry = table_entry(i, &count);

            if (entry && (unsigned long long)*(const int32_t*)entry == sender - 1)
            {
                copy_name(entry, out, size);
                copy_clan(entry, clan, clan_size);

                return out[0] != 0;
            }
        }
    }

    return false;
}

static void clan_of(const char* name, char* clan, size_t size)
{
    int32_t count = 0;

    clan[0] = 0;
    table_entry(0, &count);

    for (int32_t i = 0; i < count; ++i)
    {
        const uint8_t* const entry = table_entry(i, &count);
        char seen[ENTRY_NAME_MAX + 1];

        if (!entry)
            continue;

        copy_name(entry, seen, sizeof(seen));

        if (!strcmp(seen, name))
        {
            copy_clan(entry, clan, size);
            return;
        }
    }
}

static void sender_label(const char* name, const char* clan, char* out, size_t size)
{
    if (clan[0] && name[0] != '[')
        snprintf(out, size, "[%s]%s: ", clan, name);
    else
        snprintf(out, size, "%s: ", name);
}

static constexpr char TEXTCHAT_DVAR[] = "textchat_enable";
static constexpr char STAMP_DVAR[] = "textchat_show_timestamps";
static constexpr char CHANNEL_DVAR[] = "textchat_show_channel";
static const char* const SHOW_DVARS[] = { "textchat_show_all", "textchat_show_team", "textchat_show_party" };

static constexpr char FEED_DVAR[] = "codx_chat_feed";
static constexpr char TYPING_DVAR[] = "codx_chat_typing";
static constexpr char NATIVE_DVAR[] = "codx_chat_native";
static constexpr char SHOWN_DVAR[] = "codx_chat_typing_shown";
static constexpr char COLORS_DVAR[] = "codx_chat_colors";
static constexpr char FEED_RECORD = 0x1E;
static constexpr char FEED_FIELD = 0x1F;
static constexpr size_t FEED_MAX = 1000;
static constexpr int COLOR_REFRESH_FRAMES = 60;
static constexpr char TYPING_LUA[] = "local f = rawget(_G, \"CoDxChatTyping\") if type(f) == \"function\" then f() end";

static bool g_dvars_made = false;
static int g_color_frames = 0;
static char g_typing_sent[OVERLAY_INPUT_LEN + 64] = "";
static int32_t g_typing_player = -1;
static uint64_t g_typing_since = 0;
static constexpr uint64_t TYPING_ACK_US = 600000;
static constexpr uintptr_t LOCAL_CLIENT_ENTRY = 32;

static bool channel_hidden(int channel)
{
    return !t7_dvar_on(SHOW_DVARS[channel], true);
}

static void channel_color(int channel, char* out, size_t size)
{
    const uintptr_t dvar = channel >= 0 && channel <= 2 ? t7_dvar_find(T7_CHAT_COLORS[channel]) : 0;

    if (!dvar)
    {
        snprintf(out, size, "255 255 255");
        return;
    }

    const uint8_t* const rgba = (const uint8_t*)(dvar + T7_DVAR_CURRENT);

    snprintf(out, size, "%d %d %d", rgba[0], rgba[1], rgba[2]);
}

static void make_dvars()
{
    if (g_dvars_made)
        return;

    g_dvars_made = true;

    t7_chat_settings_register();
}

static void publish_colors()
{
    if (g_color_frames++ % COLOR_REFRESH_FRAMES)
        return;

    char colors[3][24];
    char value[80];

    for (int channel = 0; channel < 3; ++channel)
        channel_color(channel, colors[channel], sizeof(colors[channel]));

    snprintf(value, sizeof(value), "%s%c%s%c%s", colors[0], FEED_FIELD, colors[1], FEED_FIELD, colors[2]);

    const char* const now = t7_dvar_text(COLORS_DVAR);

    if (!now || strcmp(now, value))
        t7_dvar_set(COLORS_DVAR, value);
}

static void feed_field(char* out, size_t size, size_t* used, const char* text, char end)
{
    for (const char* p = text; p && *p && *used + 2 < size; ++p)
        if (*p != FEED_RECORD && *p != FEED_FIELD)
            out[(*used)++] = *p;

    if (*used + 1 < size)
        out[(*used)++] = end;

    out[*used] = 0;
}

static void feed_add(int channel, const char* who, const char* body, const char* clock)
{
    char name[FIELD_MAX * 2];

    str_copy(name, sizeof(name), who);

    size_t length = strlen(name);

    while (length && name[length - 1] == ' ')
        name[--length] = 0;

    char color[24];
    char number[8];
    char record[TEXT_MAX + FIELD_MAX * 3 + 64];
    size_t used = 0;

    channel_color(channel, color, sizeof(color));
    snprintf(number, sizeof(number), "%d", channel);
    record[0] = 0;

    feed_field(record, sizeof(record), &used, number, FEED_FIELD);
    feed_field(record, sizeof(record), &used, channel >= 0 && t7_dvar_on(CHANNEL_DVAR, true) ? "1" : "0", FEED_FIELD);
    feed_field(record, sizeof(record), &used, color, FEED_FIELD);
    feed_field(record, sizeof(record), &used, name, FEED_FIELD);
    feed_field(record, sizeof(record), &used, body, FEED_FIELD);
    feed_field(record, sizeof(record), &used, clock, FEED_RECORD);

    const char* keep = t7_dvar_text(FEED_DVAR);

    if (!keep)
        keep = "";

    while (strlen(keep) + used > FEED_MAX)
    {
        const char* const next = strchr(keep, FEED_RECORD);

        if (!next)
        {
            keep = "";
            break;
        }

        keep = next + 1;
    }

    char combined[FEED_MAX + sizeof(record)];

    snprintf(combined, sizeof(combined), "%s%s", keep, record);
    t7_dvar_set(FEED_DVAR, combined);
}

static int32_t typing_controller()
{
    const int player = edit_chat_player();

    if (player < 0 || player >= LOCAL_PLAYERS)
        return player < 0 ? -1 : 0;

    const uintptr_t entry = (uintptr_t)get_base_address() + t7_addr::client::localClients + (uintptr_t)player * LOCAL_CLIENT_ENTRY;

    return *(const int32_t*)(entry + 4) == player ? *(const int32_t*)(entry + 8) : player;
}

static void publish_typing()
{
    char prompt[OVERLAY_LABEL_LEN];
    char text[OVERLAY_INPUT_LEN];
    char value[sizeof(g_typing_sent)];
    int cursor = 0;
    bool overwrite = false;
    const bool typing = overlay_chat_input_state(prompt, sizeof(prompt), text, sizeof(text), &cursor, &overwrite);

    value[0] = 0;

    if (typing)
    {
        const int channel = strstr(prompt, "Team") ? 1 : strstr(prompt, "Party") ? 2 : 0;
        const int length = (int)strlen(text);
        char color[24];

        if (cursor < 0 || cursor > length)
            cursor = length;

        channel_color(channel, color, sizeof(color));
        snprintf(value, sizeof(value), "%d%c%s%c%.*s%s%s%c%d", channel, FEED_FIELD, color, FEED_FIELD, cursor, text, overwrite ? "_" : "|", text + cursor, FEED_FIELD,
            (int)typing_controller());
    }

    const bool native = t7_dvar_on(NATIVE_DVAR, false);
    const uint64_t now = sceKernelGetProcessTime();

    if (typing && g_typing_player < 0)
    {
        g_typing_player = typing_controller();
        g_typing_since = now;
        t7_dvar_set(SHOWN_DVAR, "0");
    }
    else if (!typing)
    {
        g_typing_player = -1;
    }

    const bool acknowledged = typing && native && t7_dvar_on(SHOWN_DVAR, false);

    overlay_set_chat_native_input(native && (!typing || acknowledged || now - g_typing_since <= TYPING_ACK_US));

    if (!strcmp(value, g_typing_sent))
        return;

    str_copy(g_typing_sent, sizeof(g_typing_sent), value);
    t7_dvar_set(TYPING_DVAR, value);
    t7_lua_run(TYPING_LUA);
}

static void publish(int channel, const char* who, const char* body)
{
    if (!t7_dvar_on(TEXTCHAT_DVAR, true) || (channel >= 0 && channel <= 2 && channel_hidden(channel)))
        return;

    static const char* const CHANNEL_NAMES[] = { "All", "Team", "Party" };

    char stamp[16];
    char clock[16];
    char prefix[FIELD_MAX * 3];
    size_t used = 0;

    stamp[0] = 0;
    clock[0] = 0;
    prefix[0] = 0;

    if (t7_dvar_on(STAMP_DVAR, true))
    {
        time_t now = time(nullptr);
        struct tm local = {};

        if (localtime_s(&now, &local))
        {
            snprintf(clock, sizeof(clock), "%02d:%02d:%02d", local.tm_hour, local.tm_min, local.tm_sec);
            snprintf(stamp, sizeof(stamp), "%s ", clock);
        }
    }

    if (channel >= 0 && channel <= 2 && t7_dvar_on(CHANNEL_DVAR, true))
        used += (size_t)snprintf(prefix + used, sizeof(prefix) - used, "[%s] ", CHANNEL_NAMES[channel]);

    if (used < sizeof(prefix))
        snprintf(prefix + used, sizeof(prefix) - used, "%s", who);

    char line[TEXT_MAX + FIELD_MAX * 3 + sizeof(stamp)];

    snprintf(line, sizeof(line), "^7%s%s%s", stamp, prefix, body);
    log_strict("chat", "%s%s%s", stamp, prefix, body);
    log_console(line);

    snprintf(line, sizeof(line), "^7%s^;%s^7%s", stamp, prefix, body);
    overlay_add_chat(line);
    feed_add(channel, who, body, clock);
}

void t7_chat_receive(bool team, const char* raw)
{
    if (!raw || !raw[0])
        return;

    char colour[FIELD_MAX] = "^7";
    char name[FIELD_MAX] = "";
    char state[FIELD_MAX] = "";
    char channel[FIELD_MAX] = "";
    char message[TEXT_MAX] = "";

    const size_t key_length = strlen(CHAT_KEY);
    bool parsed = false;

    if (raw[0] == TOKEN_MARK && !strncmp(raw + 1, CHAT_KEY, key_length) && raw[1 + key_length] == ARGUMENT_MARK)
    {
        const char* first = raw + 2 + key_length;
        const char* second = strchr(first, ARGUMENT_MARK);
        const char* last = strrchr(raw, ARGUMENT_MARK);

        if (second && last && last > second)
        {
            const char* name_start = second + 1;
            const char* name_end = name_start;

            while (name_end < last && *name_end != TOKEN_MARK)
                ++name_end;

            const char* state_start = name_end < last ? name_end + 1 : last;
            const char* channel_start = state_start;

            while (channel_start < last && *channel_start != TOKEN_MARK)
                ++channel_start;

            if (channel_start < last)
                ++channel_start;

            copy_until(first, second, colour, sizeof(colour));
            copy_until(name_start, name_end, name, sizeof(name));
            copy_until(state_start, channel_start > state_start ? channel_start - 1 : state_start, state, sizeof(state));
            copy_until(channel_start, last, channel, sizeof(channel));

            const char* body = last + 1;

            if (body[0] == '^' && body[1])
                body += 2;

            clean_copy(body, message, sizeof(message));
            parsed = true;
        }
    }

    if (!parsed)
        clean_copy(raw, message, sizeof(message));

    if (colour[0] != '^')
        snprintf(colour, sizeof(colour), "^7");

    const char* const state_text = state[0] ? translate(STATES, sizeof(STATES) / sizeof(STATES[0]), state) : "Playing";
    const char* const channel_text = channel[0] ? translate(CHANNELS, sizeof(CHANNELS) / sizeof(CHANNELS[0]), channel) : (team ? "Team" : "All");

    char who[FIELD_MAX * 2];

    (void)colour;
    (void)state_text;

    const int channel_index = !strcmp(channel_text, "Team") ? 1 : !strcmp(channel_text, "Party") ? 2 : 0;

    if (parsed && name[0])
    {
        char clan[ENTRY_CLAN_MAX + 1];

        clan_of(name, clan, sizeof(clan));
        sender_label(name, clan, who, sizeof(who));
    }
    else
    {
        who[0] = 0;
    }

    publish(parsed && name[0] ? channel_index : (team ? 1 : 0), who, message);
}

void t7_chat_receive_extended(const char* raw)
{
    if (!raw || !raw[0])
        return;

    unsigned long long sender = 0;
    int state = 0;
    int channel = 0;
    int used = 0;
    char message[TEXT_MAX];
    char who[FIELD_MAX * 2];

    if (sscanf(raw, "%llu %d %d %n", &sender, &state, &channel, &used) < 3 || used <= 0)
    {
        clean_copy(raw, message, sizeof(message));
        publish(-1, "", message);

        return;
    }

    clean_copy(raw + used, message, sizeof(message));

    const bool server = sender == NO_SENDER_32 || sender == NO_SENDER_64;

    (void)state;

    char name[ENTRY_NAME_MAX + 1] = "";
    char clan[ENTRY_CLAN_MAX + 1] = "";

    const int own = server ? -1 : identity_slot_of((uint64_t)sender);

    if (server)
        snprintf(name, sizeof(name), "Server");
    else if (!find_sender(sender, name, sizeof(name), clan, sizeof(clan)) && own >= 0 && own < LOCAL_PLAYERS)
    {
        t7_name_get(own, name, sizeof(name));
        t7_clanname_get(own, clan, sizeof(clan));
    }

    if (!server && !name[0])
        snprintf(name, sizeof(name), "Player %llu", sender);

    sender_label(name, clan, who, sizeof(who));
    publish(channel == 1 ? 1 : channel == 2 ? 2 : 0, who, message);
}

static constexpr int OUT_SLOTS = 8;
static constexpr size_t OUT_MAX = 400;
static constexpr size_t OUT_TEXT_MAX = 128;

static char g_out[OUT_SLOTS][OUT_MAX];
static int32_t g_out_client[OUT_SLOTS];
static volatile int g_out_count = 0;
static volatile int g_out_lock = 0;

struct channel_word_t
{
    const char* word;
    int         channel;
};

static const channel_word_t CHANNEL_WORDS[] = {
    { "say", 0 },
    { "say_team", 1 },
    { "say_party", 2 },
};

bool t7_chat_channel(const char* word, int32_t* channel)
{
    for (const channel_word_t& entry : CHANNEL_WORDS)
        if (!strcasecmp(word, entry.word))
        {
            *channel = entry.channel;
            return true;
        }

    return false;
}

bool t7_chat_send(int32_t channel, const char* typed)
{
    int32_t local = console_player() > 0 ? console_player() : t7_join_local_client();

    if (local < 0 || local >= LOCAL_PLAYERS)
        local = 0;

    const int32_t* const state = t7_join_ui_field(local, JOIN_UI_CONN_STATE);
    const uintptr_t connections = *(const uintptr_t*)((uintptr_t)get_base_address() + t7_addr::client::connections);

    if (!connections || !state || *state != JOIN_STATE_ACTIVE)
        return false;

    const char* text = typed;

    while (*text == ' ')
        ++text;

    size_t text_length = strlen(text);

    if (text_length >= 2 && text[0] == '"' && text[text_length - 1] == '"')
    {
        ++text;
        text_length -= 2;
    }

    char clean[OUT_TEXT_MAX + 1];
    size_t used = 0;

    for (size_t i = 0; i < text_length && used < OUT_TEXT_MAX; ++i)
        clean[used++] = (uint8_t)text[i] < 0x20 ? ' ' : text[i];

    clean[used] = 0;

    if (!used)
        return true;

    spin_lock(&g_out_lock);

    if (g_out_count < OUT_SLOTS)
    {
        snprintf(g_out[g_out_count], OUT_MAX, "chat %d %s", channel, clean);
        g_out_client[g_out_count] = local;
        g_out_count = g_out_count + 1;
    }

    spin_unlock(&g_out_lock);

    return true;
}

void t7_chat_frame()
{
    make_dvars();
    publish_colors();
    overlay_set_chat_native(t7_dvar_on(NATIVE_DVAR, false));
    publish_typing();

    while (g_out_count)
    {
        char message[OUT_MAX];
        int32_t local = 0;

        spin_lock(&g_out_lock);

        const bool any = g_out_count > 0;

        if (any)
        {
            str_copy(message, sizeof(message), g_out[0]);
            local = g_out_client[0];

            for (int i = 1; i < g_out_count; ++i)
            {
                memcpy(g_out[i - 1], g_out[i], OUT_MAX);
                g_out_client[i - 1] = g_out_client[i];
            }

            g_out_count = g_out_count - 1;
        }

        spin_unlock(&g_out_lock);

        if (!any)
            break;

        if (!t7_dvar_on(TEXTCHAT_DVAR, true))
        {
            notify("CoD-x: text chat is turned off in the chat options");

            continue;
        }

        ((uint64_t (*)(int32_t, const char*, double, uint64_t, uint64_t, int32_t, int32_t))((uintptr_t)get_base_address() + t7_addr::client::CL_AddReliableCommand))(local, message, 0.0, 0, 0, 0, 0);
    }
}
