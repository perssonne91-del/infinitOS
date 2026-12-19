#ifndef INFINITOS_TERMINAL_H
#define INFINITOS_TERMINAL_H

#include <stddef.h>

#define TERMINAL_LINE_CAPACITY 96
#define TERMINAL_OUTPUT_CAPACITY 256

struct terminal_state {
    char line[TERMINAL_LINE_CAPACITY];
    size_t length;
    char output[TERMINAL_OUTPUT_CAPACITY];
};

void terminal_state_init(struct terminal_state *state);
void terminal_state_clear_line(struct terminal_state *state);
void terminal_state_input(struct terminal_state *state, char c);
void terminal_state_backspace(struct terminal_state *state);
int terminal_state_execute(struct terminal_state *state, const char *date,
                           const char *time, int rtc_valid);

#endif
