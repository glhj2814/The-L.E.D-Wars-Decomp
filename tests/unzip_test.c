/* Unpacks each zip named on the command line: unzip_test GAMEDIR USERDIR ZIP...; prints the folder or what is wrong. Driven by tests/unzip_test.py. */
#include "host.h"
#include "unzip.h"
void logf_(const char *f, ...) { (void)f; }
int main(int n, char **v) { int i; for (i = 3; i < n; i++) { char o[MAX_PATH]; const char *b = strrchr(v[i], '\\'), *w = mod_unzip(v[i], b ? b + 1 : v[i], v[1], v[2], o); printf("%s|%s\n", w ? "BAD" : "OK", w ? w : o); } return 0; }
