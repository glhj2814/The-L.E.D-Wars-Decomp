/* The HD files in userdata\hd: what is there, making them with the Python tools, and removing them. */
#include "launcher.h"

static HWND g_wnd; static CRITICAL_SECTION g_cs; static Job g_job; static HANDLE g_jobobj; static volatile LONG g_cancel;

void hd_init(HWND w) { g_wnd = w; InitializeCriticalSection(&g_cs); }
void hd_dirname(wchar_t *out) { if (!GetEnvironmentVariableW(L"LEDWARS_HDDIR", out, PATHN)) join(out, g_userdir, L"hd"); }
void hd_job(Job *out) { EnterCriticalSection(&g_cs); *out = g_job; LeaveCriticalSection(&g_cs); }

/* ---- the files the tools make: art.pack; a film and its speech per film of the game; a sound per sound of the game.
   Half-written .tmp files of those count too. Nothing else in the folder is touched. ---- */
static void one(const wchar_t *path, int remove, HdInfo *info) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &d) && !(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (!remove || DeleteFileW(path))) { size_t n = wcslen(path); info->partial += n > 4 && !wcscmp(path + n - 4, L".tmp"); info->files++; info->bytes += (unsigned long long)d.nFileSizeHigh << 32 | d.nFileSizeLow; }
}
/* every file of the game that matches, as <sub>\STEM + ext */
static void like(const wchar_t *match, const wchar_t *sub, const wchar_t *ext, int remove, HdInfo *info) {
    wchar_t hd[PATHN], dir[PATHN], p[PATHN], q[PATHN], n[MAX_PATH + 8], *dot; WIN32_FIND_DATAW f; HANDLE h;
    hd_dirname(hd); join(dir, hd, sub); join(q, g_gamedir, match); h = FindFirstFileW(q, &f); if (h == INVALID_HANDLE_VALUE) return;
    do { wcscpy(n, f.cFileName); dot = wcsrchr(n, L'.'); if (dot) *dot = 0; wcscat(n, ext); join(p, dir, n); one(p, remove, info); } while (FindNextFileW(h, &f));
    FindClose(h); if (remove) RemoveDirectoryW(dir);              /* only goes if empty */
}
static void each(int kind, int remove, HdInfo *info) {
    wchar_t hd[PATHN], p[PATHN]; hd_dirname(hd);
    if (kind == HD_ART) { join(p, hd, L"art.pack"); one(p, remove, info); join(p, hd, L"art.pack.tmp"); one(p, remove, info); return; }
    if (!g_gameok) return;
    if (kind == HD_FILMS) { like(L"GFX\\*.SMK", L"films", L".hdv", remove, info); like(L"GFX\\*.SMK", L"films", L".tmp", remove, info); }
    else { like(L"SOUND\\*.WAV", L"sound", L".WAV", remove, info); like(L"SOUND\\*.WAV", L"sound", L".tmp", remove, info); like(L"GFX\\*.SMK", L"films", L".wav", remove, info); }
}
HdInfo hd_info(int kind) { HdInfo i = {0, 0, 0}; each(kind, 0, &i); return i; }
int hd_delete(int kind) { HdInfo i = {0, 0, 0}; wchar_t hd[PATHN], m[PATHN]; if (kind == HD_SOUND) { hd_dirname(hd); join(m, hd, L"sound\\ai_voices.txt"); DeleteFileW(m); } each(kind, 1, &i); hd_dirname(hd); RemoveDirectoryW(hd); return i.files; }

/* ---- where things are ---- */
void ai_dir(wchar_t *out) { join(out, g_userdir, L"ai"); }
static void tools_dir(wchar_t *out) { if (!GetEnvironmentVariableW(L"LEDWARS_TOOLS", out, PATHN)) join(out, g_base, L"tools"); }
static void venv_python(wchar_t *out) { wchar_t d[PATHN]; ai_dir(d); join(out, d, L"venv\\Scripts\\python.exe"); }
/* the tools run in the venv the player agreed to; LEDWARS_PYTHON is for developers */
static int tool_python(wchar_t *out) { if (GetEnvironmentVariableW(L"LEDWARS_PYTHON", out, PATHN)) return file_exists(out); venv_python(out); return file_exists(out); }
static const char *const g_feature[AI_FEATURES] = {"sound", "art", "films", "voices"};
int ai_installed(int feature) {
    wchar_t d[PATHN], p[PATHN]; char l[80], want[80]; FILE *f; int found = 0;
    if (GetEnvironmentVariableW(L"LEDWARS_PYTHON", p, PATHN)) return 1;
    venv_python(p); if (!file_exists(p)) return 0;
    ai_dir(d); join(p, d, L"installed.txt"); f = _wfopen(p, L"r"); if (!f) return 0;
    _snprintf(want, 79, "feature %s\n", g_feature[feature]); want[79] = 0;
    while (fgets(l, sizeof l, f)) if (!strcmp(l, want)) found = 1;
    fclose(f); return found;
}
int ai_present(void) { wchar_t d[PATHN], p[PATHN]; ai_dir(d); join(p, d, L"ledwars-ai.txt"); return file_exists(p); }

/* walk a folder: count its bytes, or take it away. Links are removed, never followed. */
static unsigned long long walk(const wchar_t *dir, int remove, const wchar_t *keep) {
    wchar_t q[PATHN], p[PATHN]; WIN32_FIND_DATAW f; HANDLE h; unsigned long long n = 0;
    if (_snwprintf(q, PATHN - 1, L"%s\\*", dir) < 0) return 0; q[PATHN - 1] = 0; h = FindFirstFileW(q, &f); if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || (keep && !_wcsicmp(f.cFileName, keep))) continue;
        if (_snwprintf(p, PATHN - 1, L"%s\\%s", dir, f.cFileName) < 0) continue; p[PATHN - 1] = 0;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) n += walk(p, remove, NULL); if (remove) RemoveDirectoryW(p); }
        else { n += (unsigned long long)f.nFileSizeHigh << 32 | f.nFileSizeLow; if (remove) { if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p); } }
    } while (FindNextFileW(h, &f));
    FindClose(h); return n;
}
/* \\?\ so that the deep folders of PyTorch are reached too */
static void deep(wchar_t *out) { wchar_t d[PATHN], full[PATHN]; ai_dir(d); if (!GetFullPathNameW(d, PATHN, full, NULL)) wcscpy(full, d); _snwprintf(out, PATHN - 1, full[0] == L'\\' ? L"%s" : L"\\\\?\\%s", full); out[PATHN - 1] = 0; }
unsigned long long ai_bytes(void) { wchar_t d[PATHN]; deep(d); return walk(d, 0, NULL); }

int hd_voices(void) {
    wchar_t hd[PATHN], p[PATHN]; char l[16] = ""; FILE *f; hd_dirname(hd); join(p, hd, L"sound\\ai_voices.txt"); f = _wfopen(p, L"r"); if (!f) return 0;
    if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); return !strncmp(l, "done", 4) ? 1 : 2;
}
static void voices_mark(const char *what) {
    wchar_t hd[PATHN], p[PATHN]; FILE *f; hd_dirname(hd); join(p, hd, L"sound\\ai_voices.txt");
    if (!what) { DeleteFileW(p); return; }
    f = _wfopen(p, L"w"); if (f) { fputs(what, f); fclose(f); }
}

/* the player's own Python, to set the tools up with: the usual places, then the PATH */
int find_pythons(wchar_t out[][PATHN], int max) {
    static const wchar_t *const ver[] = {L"312", L"313", L"311", L"310"}; wchar_t p[PATHN], root[PATHN]; int i, r, n = 0; DWORD len;
    if (GetEnvironmentVariableW(L"LEDWARS_SETUP_PYTHON", out[0], PATHN)) return file_exists(out[0]);
    for (i = 0; i < 4; i++) for (r = 0; r < 2; r++) {
        if (!GetEnvironmentVariableW(r ? L"ProgramFiles" : L"LOCALAPPDATA", root, PATHN)) continue;
        _snwprintf(p, PATHN - 1, L"%s%s\\Python%s\\python.exe", root, r ? L"" : L"\\Programs\\Python", ver[i]); p[PATHN - 1] = 0;
        if (n < max && file_exists(p)) wcscpy(out[n++], p);
    }
    {   /* not the Store stand-in that only opens the Store */
        static wchar_t path[32768]; wchar_t *d, *e;
        if (!GetEnvironmentVariableW(L"PATH", path, 32767)) return n;
        for (d = path; d && n < max; d = e ? e + 1 : NULL) {
            e = wcschr(d, L';'); len = (DWORD)(e ? e - d : wcslen(d)); if (!len || len >= PATHN - 16) continue;
            wcsncpy(p, d, len); p[len] = 0; if (wcsstr(p, L"WindowsApps") || !(p[1] == L':' || p[0] == L'\\')) continue;
            join(root, p, L"python.exe"); if (file_exists(root)) wcscpy(out[n++], root);
        }
    }
    return n;
}

/* ---- running a tool, all of its processes in one job so that Cancel stops them ---- */
static HANDLE run(wchar_t *cmd, HANDLE job, HANDLE *rd) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE}; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; HANDLE w, nul; BOOL ok;
    if (!CreatePipe(rd, &w, &sa, 0)) return NULL; SetHandleInformation(*rd, HANDLE_FLAG_INHERIT, 0);
    nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = w; si.hStdInput = nul;
    ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL, &si, &pi);
    CloseHandle(w); CloseHandle(nul); if (!ok) { CloseHandle(*rd); return NULL; }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread); CloseHandle(pi.hThread); return pi.hProcess;
}
static void say(int percent, const wchar_t *text) {
    EnterCriticalSection(&g_cs); if (percent >= 0) g_job.percent = percent; wcsncpy(g_job.text, text, 299); g_job.text[299] = 0; LeaveCriticalSection(&g_cs);
    PostMessageW(g_wnd, WM_HD, 0, 0);
}
static void finish(int failed, const wchar_t *text) {
    EnterCriticalSection(&g_cs); g_job.running = 0; g_job.failed = failed; g_job.done = 1; wcsncpy(g_job.text, text, 299); g_job.text[299] = 0; LeaveCriticalSection(&g_cs);
    PostMessageW(g_wnd, WM_HD, 0, 0);
}
static wchar_t g_cmd[PATHN * 6], g_missing[1500];
void job_missing(wchar_t *out, int room) { EnterCriticalSection(&g_cs); wcsncpy(out, g_missing, room - 1); out[room - 1] = 0; LeaveCriticalSection(&g_cs); }
static DWORD WINAPI work(void *arg) {
    HANDLE rd, proc; char buf[4096], line[600], last[600] = "", module[80] = "", *m; DWORD got, i, code = 1; int n = 0, pct; wchar_t w[700], logp[PATHN]; FILE *log; SYSTEMTIME t;
    int build = g_job.kind == HD_BUILD; DWORD avail;
    (void)arg; join(logp, g_userdir, build ? L"build.log" : L"hd_tools.log"); CreateDirectoryW(g_userdir, NULL); log = _wfopen(logp, build ? L"wb" : L"ab");     /* a build log is large: only the last */
    if (log) { char u[PATHN * 8]; WideCharToMultiByte(CP_UTF8, 0, g_cmd, -1, u, sizeof u, NULL, NULL); GetLocalTime(&t); fprintf(log, "\r\n---- %04u-%02u-%02u %02u:%02u ----\r\n%s\r\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, u); }
    proc = run(g_cmd, g_jobobj, &rd);
    if (!proc) { if (log) fclose(log); finish(1, L"Python could not be started."); return 0; }
    for (;;) {      /* a helper a compiler leaves behind may keep the pipe open: stop once the tool itself has ended and all is read */
        DWORD ended = WaitForSingleObject(proc, 0) == WAIT_OBJECT_0;
        if (!PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL)) break;
        if (!avail) { if (ended) break; Sleep(50); continue; }
        if (!ReadFile(rd, buf, sizeof buf, &got, NULL) || !got) break;
        if (log) { fwrite(buf, 1, got, log); fflush(log); }
        for (i = 0; i < got; i++) {
            if (buf[i] != '\n' && buf[i] != '\r') { if (n < (int)sizeof line - 1) line[n++] = buf[i]; continue; }
            line[n] = 0; if (!n) continue; n = 0;
            if (sscanf(line, "progress %d%%", &pct) == 1) { m = strchr(line, '%') + 1; while (*m == ' ') m++; if (!MultiByteToWideChar(CP_UTF8, 0, m, -1, w, 700)) w[0] = 0; say(pct < 0 ? 0 : pct > 100 ? 100 : pct, w); }
            else if (build && !strncmp(line, "missing: ", 9)) { if (MultiByteToWideChar(CP_UTF8, 0, line + 9, -1, w, 700)) { EnterCriticalSection(&g_cs); _snwprintf(g_missing + wcslen(g_missing), 1499 - wcslen(g_missing), L"%s%s", *g_missing ? L"\n" : L"", w); g_missing[1499] = 0; LeaveCriticalSection(&g_cs); } }
            else { strcpy(last, line); if (!build && MultiByteToWideChar(CP_UTF8, 0, line, -1, w, 700)) say(-1, w); if ((m = strstr(line, "No module named '")) != NULL) sscanf(m + 17, "%79[^'.]", module); }
        }
    }
    if (n) { line[n] = 0; strcpy(last, line); }
    WaitForSingleObject(proc, INFINITE); GetExitCodeProcess(proc, &code); CloseHandle(proc); CloseHandle(rd); if (log) { fprintf(log, "exit %lu%s\r\n", code, g_cancel ? ", cancelled" : ""); fclose(log); }
    if (g_job.kind == HD_VOICES && !g_cancel && !code) voices_mark("done");
    if (g_cancel) finish(0, L"Cancelled.");
    else if (!code) { wcscpy(w, build ? g_job.text : L"Done."); finish(0, w); }
    else if (!strncmp(last, "error: ", 7)) { if (!MultiByteToWideChar(CP_UTF8, 0, last + 7, -1, w, 300)) w[0] = 0; w[299] = 0; finish(1, w); }
    else if (*module) { _snwprintf(w, 699, L"This Python is missing the package \"%hs\". Install it, then try again.", module); w[699] = 0; finish(1, w); }
    else { wchar_t l[300]; if (!MultiByteToWideChar(CP_UTF8, 0, last, -1, l, 300)) l[0] = 0; l[299] = 0; _snwprintf(w, 699, L"It did not work, see %s. %s", build ? L"build.log" : L"hd_tools.log", l); w[699] = 0; finish(1, w); }
    return 0;
}
static int job_begin(int kind) {
    if (g_job.running) return 0;
    EnterCriticalSection(&g_cs); memset(&g_job, 0, sizeof g_job); g_job.kind = kind; g_job.running = 1; g_job.since = GetTickCount64(); LeaveCriticalSection(&g_cs); g_cancel = 0; return 1;
}
static void job_run(void) {
    HANDLE t; JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim;
    if (g_jobobj) CloseHandle(g_jobobj); g_jobobj = CreateJobObjectW(NULL, NULL); memset(&lim, 0, sizeof lim); lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_jobobj, JobObjectExtendedLimitInformation, &lim, sizeof lim);
    SetEnvironmentVariableW(L"PYTHONIOENCODING", L"utf-8"); SetEnvironmentVariableW(L"PYTHONPATH", NULL); SetEnvironmentVariableW(L"PYTHONHOME", NULL);
    say(0, L"Starting...");
    t = CreateThread(NULL, 0, work, NULL, 0, NULL); if (t) CloseHandle(t); else finish(1, L"Could not start.");
}
int job_tool(int kind, const wchar_t *cmd) {
    if (!job_begin(kind)) return 0;
    EnterCriticalSection(&g_cs); g_missing[0] = 0; LeaveCriticalSection(&g_cs); wcsncpy(g_cmd, cmd, PATHN * 6 - 1); g_cmd[PATHN * 6 - 1] = 0; job_run(); return 1;
}
static void add(wchar_t *cmd, const wchar_t *name, const wchar_t *value) { size_t n = wcslen(cmd); _snwprintf(cmd + n, PATHN * 6 - 1 - n, L" %s \"%s\"", name, value); cmd[PATHN * 6 - 1] = 0; }
void hd_start(int kind) {
    static const wchar_t *const script[] = {L"hdart\\make_art.py", L"hdart\\make_films.py", L"hdaudio\\make_sound.py", L"hdaudio\\ai_voice.py"};
    static const int needs[] = {AI_ART, AI_FILMS, AI_SOUND, AI_VOICES};
    wchar_t py[PATHN], tools[PATHN], path[PATHN], models[PATHN], out[PATHN], d[PATHN];
    if (!job_begin(kind)) return;
    tools_dir(tools); join(path, tools, script[kind]); hd_dirname(out); ai_dir(d);
    if (!GetEnvironmentVariableW(L"LEDWARS_MODELS", models, PATHN)) join(models, d, L"models");
    if (!g_gameok) finish(1, L"Choose the game folder first.");
    else if (!ai_installed(needs[kind]) || !tool_python(py)) finish(1, L"Not installed. Use Set up AI tools first.");
    else if (!file_exists(path)) { wchar_t w[300]; _snwprintf(w, 299, L"The tool is missing: %s", path); w[299] = 0; finish(1, w); }
    else if (kind == HD_VOICES && hd_voices()) finish(1, L"Create enhanced sound again first.");
    else {
        _snwprintf(g_cmd, PATHN * 6 - 1, L"\"%s\" -u -B -s \"%s\"", py, path); g_cmd[PATHN * 6 - 1] = 0;
        if (kind == HD_VOICES) {
            add(g_cmd, L"--in", out); add(g_cmd, L"--out", out);
            if (!GetEnvironmentVariableW(L"LEDWARS_UNIVERSR", path, PATHN)) join(path, d, L"universr");
            add(g_cmd, L"--universr", path); voices_mark("partial");
        } else {
            add(g_cmd, L"--game", g_gamedir); add(g_cmd, L"--out", out);
            if (kind != HD_SOUND) add(g_cmd, L"--models", models); else voices_mark(NULL);
            join(tools, g_base, L"ledwars-smk.dll");       /* the film decoder, so that no C compiler is needed */
            if (kind != HD_ART && file_exists(tools)) add(g_cmd, L"--smkdll", tools);
        }
        job_run();
    }
}

/* ---- the optional tools: what there is (no network), setting them up, removing them ---- */
static Plan g_plan; static int g_nvidia; static wchar_t g_planpy[PATHN];     /* the Python the list was read with */
void ai_plan(Plan *out) { EnterCriticalSection(&g_cs); *out = g_plan; LeaveCriticalSection(&g_cs); }
/* python setup_ai.py --list L --dir userdata\ai --variant V --have F, ready for --plan or --install */
static int setup_cmd(wchar_t *cmd, const wchar_t *py) {
    wchar_t tools[PATHN], p[PATHN], v[16];
    tools_dir(tools); join(p, tools, L"setup_ai.py"); if (!file_exists(p)) return 0;
    _snwprintf(cmd, PATHN * 6 - 1, L"\"%s\" -I -u -B \"%s\"", py, p); cmd[PATHN * 6 - 1] = 0;
    if (GetEnvironmentVariableW(L"LEDWARS_AI_LIST", p, PATHN)) add(cmd, L"--list", p);
    ai_dir(p); add(cmd, L"--dir", p);
    if (!GetEnvironmentVariableW(L"LEDWARS_AI_VARIANT", v, 16)) wcscpy(v, g_nvidia ? L"cu126" : L"cpu");
    add(cmd, L"--variant", v); add(cmd, L"--have", g_base); if (GetEnvironmentVariableW(L"LEDWARS_AI_HAVE", p, PATHN)) add(cmd, L"--have", p);
    return 1;
}
static void wide(wchar_t *out, int room, const char *s) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, room)) out[0] = 0; out[room - 1] = 0; }
static void plan_line(Plan *p, char *l) {
    char *f[10], *s = l; int n = 0, i;
    while (n < 10) { f[n++] = s; s = strchr(s, '\t'); if (!s) break; *s++ = 0; }
    if (!strcmp(f[0], "py") && n >= 3) { wide(p->python, 16, f[1]); wide(p->variant, 16, f[2]); p->state = PLAN_READY; }
    else if (!strcmp(f[0], "comp") && n >= 8 && p->ncomps < AI_COMPS) {
        Comp *c = &p->comp[p->ncomps++]; strncpy(c->id, f[1], 31); c->down = _strtoui64(f[2], NULL, 10); c->disk = _strtoui64(f[3], NULL, 10); c->state = atoi(f[4]);
        wide(c->title, 120, f[5]); wide(c->hosts, 160, f[6]); wide(c->licence, 200, f[7]);
    } else if (!strcmp(f[0], "feat") && n >= 6) for (i = 0; i < AI_FEATURES; i++) if (!strcmp(f[1], g_feature[i])) {
        Feature *x = &p->feat[i]; char *c = f[4], *e; int k; wide(x->name, 60, f[2]); x->installed = atoi(f[3]); wide(x->what, 300, f[5]);
        for (; c && *c; c = e) { e = strchr(c, ','); if (e) *e++ = 0; for (k = 0; k < p->ncomps; k++) if (!strcmp(p->comp[k].id, c)) x->comps |= 1u << k; }
    } else if (!strncmp(f[0], "error: ", 7)) wide(p->error, 300, f[0] + 7);
}
static DWORD WINAPI plan_work(void *arg) {
    static wchar_t py[8][PATHN], cmd[PATHN * 6]; static char b[32768]; static Plan p; HANDLE rd, proc; DWORD got, n, code; int i, count = find_pythons(py, 8); char *l, *e; (void)arg;
    memset(&p, 0, sizeof p); p.state = PLAN_NOPYTHON;
    for (i = 0; i < count && p.state != PLAN_READY; i++) {
        memset(&p, 0, sizeof p); p.state = PLAN_FAILED; code = 1; n = 0;
        if (!setup_cmd(cmd, py[i])) { wcscpy(p.error, L"setup_ai.py is missing from the tools folder."); break; }
        wcscat(cmd, L" --plan"); wcscpy(g_planpy, py[i]);
        if ((proc = run(cmd, NULL, &rd)) == NULL) continue;
        while (n < sizeof b - 1 && ReadFile(rd, b + n, (DWORD)(sizeof b - 1 - n), &got, NULL) && got) n += got; b[n] = 0;
        WaitForSingleObject(proc, 60000); GetExitCodeProcess(proc, &code); CloseHandle(proc); CloseHandle(rd);
        for (l = b; *l; l = e) { e = l + strcspn(l, "\r\n"); while (*e == '\r' || *e == '\n') *e++ = 0; plan_line(&p, l); }
        if (code == 3) p.state = PLAN_NOPYTHON; else if (code) { p.state = PLAN_FAILED; if (!*p.error) wcscpy(p.error, L"The list of tools could not be read."); }
    }
    EnterCriticalSection(&g_cs); g_plan = p; LeaveCriticalSection(&g_cs); PostMessageW(g_wnd, WM_HD, 0, 0); return 0;
}
void ai_plan_start(int nvidia) {
    HANDLE t; g_nvidia = nvidia; if (g_plan.state == PLAN_WORKING) return;
    EnterCriticalSection(&g_cs); memset(&g_plan, 0, sizeof g_plan); g_plan.state = PLAN_WORKING; LeaveCriticalSection(&g_cs);
    t = CreateThread(NULL, 0, plan_work, NULL, 0, NULL); if (t) CloseHandle(t); else g_plan.state = PLAN_FAILED;
}
void ai_setup(const char *features) {
    wchar_t f[80];
    if (!job_begin(HD_SETUP)) return;
    wide(f, 80, features);
    if (!*g_planpy || !setup_cmd(g_cmd, g_planpy)) { finish(1, L"Python or setup_ai.py is missing."); return; }
    add(g_cmd, L"--install", f); job_run();
}
static DWORD WINAPI remove_work(void *arg) {
    wchar_t d[PATHN], m[PATHN]; int again; (void)arg; deep(d);
    for (again = 0; again < 5; again++) { walk(d, 1, L"ledwars-ai.txt"); if (!walk(d, 0, L"ledwars-ai.txt")) break; Sleep(500); }     /* a file may be open for a moment */ _snwprintf(m, PATHN - 1, L"%s\\ledwars-ai.txt", d); m[PATHN - 1] = 0;
    {   /* the marker goes last, so that a removal that was stopped can be done again */
        wchar_t q[PATHN]; WIN32_FIND_DATAW f; HANDLE h; int left = 0; _snwprintf(q, PATHN - 1, L"%s\\*", d); q[PATHN - 1] = 0; h = FindFirstFileW(q, &f);
        if (h != INVALID_HANDLE_VALUE) { do left += wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..") && _wcsicmp(f.cFileName, L"ledwars-ai.txt"); while (FindNextFileW(h, &f)); FindClose(h); }
        if (left) { finish(1, L"Some files could not be removed. Close other programs and try again."); return 0; }
    }
    DeleteFileW(m); RemoveDirectoryW(d); finish(0, L"Removed."); return 0;
}
void ai_remove(void) {
    HANDLE t; if (!ai_present() || !job_begin(HD_REMOVE)) return;
    say(0, L"Removing..."); t = CreateThread(NULL, 0, remove_work, NULL, 0, NULL); if (t) CloseHandle(t); else finish(1, L"Could not start.");
}
void hd_cancel(void) { if (g_job.running && g_jobobj) { g_cancel = 1; TerminateJobObject(g_jobobj, 1); } }
