#pragma once
void component_init();
bool component_supported();
bool component_enabled();
const char *component_path();
bool component_set(const char *path, bool on);
