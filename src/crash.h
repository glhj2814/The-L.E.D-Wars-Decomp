void crash_init(void); void crash_tidy(void); void crash_thread(void); void crash_line(const char *text); void crash_test(int kind);
void crash_report(Cpu *c, const char *why, u32 at, EXCEPTION_POINTERS *e);     /* does not return */
