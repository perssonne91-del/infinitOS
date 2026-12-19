#include "../src/apps/terminal.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void set_line(struct terminal_state *state, const char *text) {
    terminal_state_init(state);
    while (*text) terminal_state_input(state, *text++);
}

static void expect_command(struct terminal_state *state, const char *line,
                           const char *expected, int rtc_valid) {
    set_line(state, line);
    assert(terminal_state_execute(state, "2026-12-19", "08:50:00", rtc_valid) == 0);
    assert(strcmp(state->output, expected) == 0);
}

int main(void) {
    struct terminal_state state;
    terminal_state_init(&state);
    assert(state.length == 0 && state.line[0] == 0);
    assert(strcmp(state.output, "Type HELP for commands.") == 0);

    expect_command(&state, "help", "HELP ABOUT VERSION ECHO DATE TIME CLEAR EXIT", 1);
    expect_command(&state, "ABOUT", "Independent infinitOS x86-64 kernel preview.", 1);
    expect_command(&state, "VERSION", "infinitOS x64 development build.", 1);
    expect_command(&state, "ECHO hello world", "hello world", 1);
    expect_command(&state, "echo test", "test", 1);
    expect_command(&state, "DATE", "DATE 2026-12-19", 1);
    expect_command(&state, "TIME", "TIME 08:50:00", 1);
    expect_command(&state, "DATE", "DATE N/A", 0);
    expect_command(&state, "TIME", "TIME N/A", 0);
    expect_command(&state, "CLEAR", "", 1);
    expect_command(&state, "", "Type HELP for commands.", 1);
    expect_command(&state, "UNKNOWN", "Unknown command. Type HELP.", 1);

    set_line(&state, "EXIT");
    assert(terminal_state_execute(&state, "2026-12-19", "08:50:00", 1) == 1);

    terminal_state_init(&state);
    for (unsigned i = 0; i < 200; i++) terminal_state_input(&state, 'A');
    assert(state.length == TERMINAL_LINE_CAPACITY - 1);
    assert(state.line[TERMINAL_LINE_CAPACITY - 1] == 0);
    terminal_state_input(&state, '\n');
    assert(state.length == TERMINAL_LINE_CAPACITY - 1);
    terminal_state_backspace(&state);
    assert(state.length == TERMINAL_LINE_CAPACITY - 2);
    terminal_state_clear_line(&state);
    assert(state.length == 0 && state.line[0] == 0);
    terminal_state_backspace(&state);
    assert(state.length == 0);

    puts("Terminal state tests passed (input, commands, RTC and bounds).");
    return 0;
}
