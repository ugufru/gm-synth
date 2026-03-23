#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdbool.h>

void display_init(bool has_virtual, const char *source_name);
void display_cleanup(void);
void display_render(void);

#endif
