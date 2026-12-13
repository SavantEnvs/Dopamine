/* Leaks are not the bug class this fleet fuzzes for: turn LeakSanitizer off at build time. */
int __lsan_is_turned_off(void) { return 1; }
