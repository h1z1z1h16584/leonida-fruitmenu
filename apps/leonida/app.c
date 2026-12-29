#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "phone.h"
#include "app_gen.h"

#define SHOWN 6
#define MAX_ROWS 96

struct row { char id[64], label[64], kind[12], path[128], name[32]; double value, step; int names; };
static struct row rows[MAX_ROWS];
static int count, first, sel, busy;
static char path[128];

static struct { char method[8], url[256], body[320], reply[65536]; int ok; } job;

/* ---- JSON: just enough for the menu's replies ---- */
static const char *skip_str(const char *p) {
    for (p++; *p && *p != '"'; p++) if (*p == '\\' && p[1]) p++;
    return *p ? p + 1 : p;
}
/* The value of a top-level key of the object at o, or NULL. */
static const char *get(const char *o, const char *key) {
    int depth = 0;
    size_t n = strlen(key);
    for (const char *p = o; *p;) {
        if (*p == '"') {
            const char *e = skip_str(p);
            if (depth == 1 && (size_t)(e - p) == n + 2 && !strncmp(p + 1, key, n)) {
                while (*e == ' ') e++;
                if (*e == ':') { for (e++; *e == ' '; e++) {} return e; }
            }
            p = e;
            continue;
        }
        if (*p == '{' || *p == '[') depth++;
        if ((*p == '}' || *p == ']') && --depth == 0) break;
        p++;
    }
    return NULL;
}
static void str(const char *v, char *out, size_t max) {
    size_t n = 0;
    if (v && *v == '"')
        for (v++; *v && *v != '"' && n + 1 < max; v++) {
            if (*v == '\\' && v[1]) v++;
            out[n++] = *v;
        }
    out[n] = 0;
}
static const char *next_item(const char *p) {
    int depth = 0;
    while (*p) {
        if (*p == '"') { p = skip_str(p); continue; }
        if (*p == '{' || *p == '[') depth++;
        else if (*p == '}' || *p == ']') { if (!depth) return NULL; depth--; }
        else if (*p == ',' && !depth) { for (p++; *p == ' '; p++) {} return p; }
        p++;
    }
    return NULL;
}
static void parse_row(const char *o, struct row *r) {
    memset(r, 0, sizeof *r);
    str(get(o, "id"), r->id, sizeof r->id);
    str(get(o, "label"), r->label, sizeof r->label);
    str(get(o, "kind"), r->kind, sizeof r->kind);
    str(get(o, "path"), r->path, sizeof r->path);
    const char *v = get(o, "value"), *s = get(o, "step"), *names = get(o, "names");
    if (v) r->value = *v == 't' ? 1 : atof(v);
    r->step = s ? atof(s) : 1;
    if (names && *names == '[') {
        int i = 0;
        for (const char *p = names + 1; p && *p != ']'; p = next_item(p), i++)
            if (i == (int)r->value) str(p, r->name, sizeof r->name);
        r->names = i;
    }
}

/* ---- HTTP to the menu, on a worker thread ---- */
static void *request(void *arg) {
    job.ok = 0;
    job.reply[0] = 0;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(8114) };
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    struct timeval t = { 4, 0 };
    if (s < 0) return NULL;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
    char req[800];
    int n = snprintf(req, sizeof req, "%s %s HTTP/1.0\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                     "Content-Length: %zu\r\nConnection: close\r\n\r\n%s", job.method, job.url, strlen(job.body), job.body);
    size_t got = 0;
    if (!connect(s, (struct sockaddr *)&a, sizeof a) && send(s, req, n, 0) == n) {
        ssize_t r;
        while (got < sizeof job.reply - 1 && (r = recv(s, job.reply + got, sizeof job.reply - 1 - got, 0)) > 0) got += r;
        job.reply[got] = 0;
        char *body = strstr(job.reply, "\r\n\r\n");
        if (body) { memmove(job.reply, body + 4, strlen(body + 4) + 1); job.ok = 1; }
    }
    close(s);
    return NULL;
}

/* ---- screen ---- */
static void describe(const struct row *r, char *out, size_t max) {
    if (!strcmp(r->kind, "toggle")) snprintf(out, max, "%s: %s", r->label, r->value ? "On" : "Off");
    else if (!strcmp(r->kind, "number")) snprintf(out, max, "%s: %g", r->label, r->value);
    else if (!strcmp(r->kind, "choice")) snprintf(out, max, "%s: %s", r->label, r->name);
    else snprintf(out, max, "%s%s", r->label, !strcmp(r->kind, "page") ? "  >" : "");
}
static void show(void) {
    static const int slot[SHOWN] = { TXT_ROW0, TXT_ROW1, TXT_ROW2, TXT_ROW3, TXT_ROW4, TXT_ROW5 };
    char text[128];
    for (int i = 0; i < SHOWN; i++) {
        text[0] = 0;
        if (first + i < count) describe(&rows[first + i], text, sizeof text);
        phone_text(slot[i], text);
    }
    if (sel < count) describe(&rows[sel], text, sizeof text), phone_text(TXT_PICKED, text);
}

static void done(void *result, int status, void *arg);
static void start(const char *method, const char *url, const char *body) {
    if (busy) return;
    snprintf(job.method, sizeof job.method, "%s", method);
    snprintf(job.url, sizeof job.url, "%s", url);
    snprintf(job.body, sizeof job.body, "%s", body);
    busy = phone_job(request, NULL, done) > 0;
    phone_text(TXT_STATUS, busy ? "Working..." : "Could not start");
}
static void load(void) {
    char url[256];
    snprintf(url, sizeof url, "/v1/page?path=%s", path);
    start("GET", url, "");
}
static void done(void *result, int status, void *arg) {
    busy = 0;
    if (status != PHONE_JOB_DONE) return;
    if (!job.ok) { phone_text(TXT_STATUS, "No menu. Allow external apps"); return; }
    char msg[96];
    str(get(job.reply, "message"), msg, sizeof msg);
    const char *list = get(job.reply, "rows"), *one = get(job.reply, "row"), *ok = get(job.reply, "ok");
    if (list && *list == '[') {
        count = 0;
        for (const char *p = list + 1; p && *p == '{' && count < MAX_ROWS; p = next_item(p))
            parse_row(p, &rows[count++]);
        if (first >= count) first = 0;
    } else if (one && *one == '{' && sel < count) {
        parse_row(one, &rows[sel]);
    }
    show();
    if (ok && *ok == 'f') phone_text(TXT_STATUS, msg[0] ? msg : "Refused");
    else phone_text(TXT_STATUS, msg[0] ? msg : "OK");
}

static void post(int press, double value) {
    struct row *r = &rows[sel];
    char body[320];
    if (press) snprintf(body, sizeof body, "{\"path\":\"%s\",\"row\":\"%s\"}", path, r->id);
    else if (!strcmp(r->kind, "toggle"))
        snprintf(body, sizeof body, "{\"path\":\"%s\",\"row\":\"%s\",\"value\":%s}", path, r->id, value ? "true" : "false");
    else snprintf(body, sizeof body, "{\"path\":\"%s\",\"row\":\"%s\",\"value\":%g}", path, r->id, value);
    start("POST", press ? "/v1/press" : "/v1/set", body);
}

static void pick(int i) {
    if (busy || i >= count) return;
    sel = i;
    struct row *r = &rows[i];
    if (!strcmp(r->kind, "page")) {
        snprintf(path, sizeof path, "%s", r->path);
        first = 0;
        load();
    } else if (!strcmp(r->kind, "toggle")) post(0, !r->value);
    else if (!strcmp(r->kind, "action")) post(1, 0);
    else if (!strcmp(r->kind, "number") || !strcmp(r->kind, "choice")) { show(); phone_page(1); }
}

static void step(int dir) {
    if (busy || sel >= count) return;
    struct row *r = &rows[sel];
    double v = r->value + dir * r->step;
    if (r->names) v = ((int)r->value + dir + r->names) % r->names;
    post(0, v);
}

void app_init(void) { load(); }
void app_tick(double now) {}

void app_event(int ev) {
    static const int row_ev[SHOWN] = { EV_LEO_ROW0, EV_LEO_ROW1, EV_LEO_ROW2, EV_LEO_ROW3, EV_LEO_ROW4, EV_LEO_ROW5 };
    for (int i = 0; i < SHOWN; i++)
        if (ev == row_ev[i]) { pick(first + i); return; }
    switch (ev) {
    case EV_LEO_MORE:
        first = first + SHOWN < count ? first + SHOWN : 0;
        show();
        break;
    case EV_LEO_UP:
        if (busy) break;
        if (path[0]) {
            char *slash = strrchr(path, '/');
            if (slash) *slash = 0; else path[0] = 0;
            first = 0;
        }
        load();
        break;
    case EV_LEO_PLUS: step(1); break;
    case EV_LEO_MINUS: step(-1); break;
    case EV_LEO_PRESS: if (!busy && sel < count) post(1, 0); break;
    case EV_LEO_DONE: phone_page(0); break;
    }
}
