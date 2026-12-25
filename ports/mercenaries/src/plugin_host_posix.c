#include "plugin_host.h"
#include <stdio.h>

const char *merc_plugins_error(void) {
    return "";
}

int merc_plugins_initialize(void *base, size_t bytes) {
    (void)base;
    (void)bytes;
    return 1;
}

int merc_plugins_update(void) {
    return 1;
}

void merc_plugins_shutdown(void) {}

void merc_plugins_show_error(void) {}
