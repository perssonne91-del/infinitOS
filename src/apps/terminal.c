#include "terminal.h"

static void copy_string(char *destination, size_t capacity, const char *source) {
    size_t index = 0;
    if (!capacity) return;
    if (!source) source = "";
    while (source[index] && index + 1 < capacity) {
        destination[index] = source[index];
        index++;
    }
    destination[index] = 0;
}

static char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') return (char)(c + ('a' - 'A'));
    return c;
}

static int command_equal(const char *a, const char *b) {
    while (*a && *b) {
        if (ascii_lower(*a) != ascii_lower(*b)) return 0;
        a++;
        b++;
    }
    return *a == *b;
}

static int command_prefix(const char *text, const char *prefix) {
    while (*prefix) {
        if (!*text || ascii_lower(*text) != ascii_lower(*prefix)) return 0;
        text++;
        prefix++;
    }
    return 1;
}

static void set_labeled_output(struct terminal_state *state, const char *label,
                               const char *value) {
    size_t offset = 0;
    while (label[offset] && offset + 1 < TERMINAL_OUTPUT_CAPACITY) {
        state->output[offset] = label[offset];
        offset++;
    }
    state->output[offset] = 0;
    copy_string(state->output + offset, TERMINAL_OUTPUT_CAPACITY - offset,
                value ? value : "N/A");
}

void terminal_state_init(struct terminal_state *state) {
    state->length = 0;
    state->line[0] = 0;
    copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, "Type HELP for commands.");
}

void terminal_state_clear_line(struct terminal_state *state) {
    state->length = 0;
    state->line[0] = 0;
}

void terminal_state_input(struct terminal_state *state, char c) {
    if (c < 32 || c > 126 || state->length + 1 >= TERMINAL_LINE_CAPACITY) return;
    state->line[state->length++] = c;
    state->line[state->length] = 0;
}

void terminal_state_backspace(struct terminal_state *state) {
    if (state->length) state->line[--state->length] = 0;
}

int terminal_state_execute(struct terminal_state *state, const char *date,
                           const char *time, int rtc_valid) {
    if (command_equal(state->line, "HELP")) {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY,
                    "HELP ABOUT VERSION ECHO DATE TIME CLEAR EXIT");
    } else if (command_equal(state->line, "ABOUT")) {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY,
                    "Independent infinitOS x86-64 kernel preview.");
    } else if (command_equal(state->line, "VERSION")) {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY,
                    "infinitOS x64 development build.");
    } else if (command_equal(state->line, "CLEAR")) {
        state->output[0] = 0;
    } else if (command_equal(state->line, "EXIT")) {
        return 1;
    } else if (command_equal(state->line, "DATE")) {
        if (rtc_valid) set_labeled_output(state, "DATE ", date);
        else copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, "DATE N/A");
    } else if (command_equal(state->line, "TIME")) {
        if (rtc_valid) set_labeled_output(state, "TIME ", time);
        else copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, "TIME N/A");
    } else if (command_equal(state->line, "ECHO")) {
        state->output[0] = 0;
    } else if (command_prefix(state->line, "ECHO ")) {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, state->line + 5);
    } else if (state->length == 0) {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, "Type HELP for commands.");
    } else {
        copy_string(state->output, TERMINAL_OUTPUT_CAPACITY, "Unknown command. Type HELP.");
    }
    return 0;
}
