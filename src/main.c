#define _GNU_SOURCE
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <threads.h>
#include <ctype.h>
#include <stdatomic.h>

#include "raylib.h"
#include "raymath.h"
#include <curl/curl.h>

#define MAX_NEWS 150

/* ===================== STRUCTURES ===================== */

typedef struct {
    char *title;
    char *description;
} NewsEntry;

typedef struct {
    NewsEntry entries[MAX_NEWS];
    int count;
    atomic_bool loading;
} AppState;

/* ===================== TEXT PROCESSING ===================== */

static char* QuickClean(char* in) {
    if (!in) return NULL;
    char* out = malloc(strlen(in) + 1);
    char* d = out; const char* s = in; bool tag = false;
    while (*s) {
        if (*s == '<') tag = true;
        else if (*s == '>') tag = false;
        else if (!tag) *d++ = *s;
        s++;
    }
    *d = 0;
    return out;
}

static bool IsConflictRelated(const char* t) {
    if (!t) return false;
    // English keywords for filtering
    const char* keys[] = { 
        "war", "attack", "missile", "drone", "conflict", 
        "strike", "army", "military", "shelling", "explosion" 
    };
    for (int i = 0; i < 10; i++) {
        if (strcasestr(t, keys[i])) return true;
    }
    return false;
}

/* ===================== NETWORKING ===================== */

static size_t WriteCallback(void *p, size_t s, size_t n, void *u) {
    size_t r = s * n;
    char **mem = (char **)u;
    size_t old_len = *mem ? strlen(*mem) : 0;
    char *tmp = realloc(*mem, old_len + r + 1);
    if (!tmp) return 0;
    *mem = tmp;
    memcpy(*mem + old_len, p, r);
    (*mem)[old_len + r] = 0;
    return r;
}

static int FetchTask(void *arg) {
    AppState *state = (AppState*)arg;
    CURL *curl = curl_easy_init();
    if (!curl) return -1;

    const char* sources[] = {
        "https://rss.dw.com/xml/rss-en-all",
        "https://feeds.bbci.co.uk/news/world/rss.xml",
        "https://lenta.ru/rss/news" // Note: This will still return Russian, but the filter will catch English keys
    };

    for (int i = 0; i < 3; i++) {
        char *raw = NULL;
        curl_easy_setopt(curl, CURLOPT_URL, sources[i]);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &raw);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "Mozilla/5.0");

        if (curl_easy_perform(curl) == CURLE_OK && raw) {
            char *p = raw;
            while ((p = strstr(p, "<item>")) && state->count < MAX_NEWS) {
                char *t1 = strstr(p, "<title>"), *t2 = strstr(p, "</title>");
                char *d1 = strstr(p, "<description>"), *d2 = strstr(p, "</description>");
                
                if (t1 && t2 && d1 && d2) {
                    char *raw_title = strndup(t1 + 7, (int)(t2 - t1 - 7));
                    char *raw_desc = strndup(d1 + 13, (int)(d2 - d1 - 13));
                    
                    char *title = QuickClean(raw_title);
                    char *desc = QuickClean(raw_desc);

                    if (IsConflictRelated(title) || IsConflictRelated(desc)) {
                        state->entries[state->count].title = title;
                        state->entries[state->count].description = desc;
                        state->count++;
                    } else {
                        free(title);
                        free(desc);
                    }
                    free(raw_title);
                    free(raw_desc);
                }
                p += 6;
            }
        }
        free(raw);
    }
    curl_easy_cleanup(curl);
    atomic_store(&state->loading, false);
    return 0;
}

/* ===================== UI RENDERING ===================== */

float DrawTextWrapped(Font font, const char *text, Vector2 pos, float width, float fontSize, float spacing, Color color) {
    if (!text || text[0] == '\0') return 0;

    float startY = pos.y;
    float curX = pos.x;
    float curY = pos.y;
    float spaceWidth = MeasureTextEx(font, " ", fontSize, spacing).x;
    float lineHeight = fontSize + 4;

    char *buffer = strdup(text);
    char *linePtr;
    char *line = strtok_r(buffer, "\n", &linePtr);

    while (line) {
        char *wordPtr;
        char *word = strtok_r(line, " ", &wordPtr);
        while (word) {
            Vector2 wordSize = MeasureTextEx(font, word, fontSize, spacing);

            if (curX + wordSize.x > pos.x + width) {
                curX = pos.x;
                curY += lineHeight;
            }

            DrawTextEx(font, word, (Vector2){ curX, curY }, fontSize, spacing, color);
            curX += wordSize.x + spaceWidth;
            word = strtok_r(NULL, " ", &wordPtr);
        }
        curX = pos.x;
        curY += lineHeight;
        line = strtok_r(NULL, "\n", &linePtr);
    }

    free(buffer);
    return (curY - startY);
}

float DrawNewsEntry(Font f, NewsEntry *en, float x, float y, float width) {
    float initialY = y;
    DrawTextEx(f, en->title, (Vector2){x, y}, 24, 1, MAROON);
    y += 30;
    float descHeight = DrawTextWrapped(f, en->description, (Vector2){x, y}, width, 18, 1, DARKGRAY);
    y += descHeight + 15;
    DrawLine(x, y, x + width, y, LIGHTGRAY);
    y += 20;
    return (y - initialY);
}

/* ===================== MAIN ===================== */

int main(void) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1000, 800, "Conflict Monitor 3.0");
    SetTargetFPS(60);

    // Default font usually handles English well, but LoadFontEx is better for custom styles
    Font font = GetFontDefault(); 

    AppState state = {0};
    atomic_init(&state.loading, false);
    thrd_t thread;

    float scrollY = 0;
    float targetScrollY = 0;
    float totalContentH = 0;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        int sw = GetScreenWidth();
        int sh = GetScreenHeight();

        Rectangle btn = { 20, 20, 140, 40 };
        bool hov = CheckCollisionPointRec(GetMousePosition(), btn);

        if (IsMouseButtonPressed(0) && hov && !atomic_load(&state.loading)) {
            for(int i=0; i<state.count; i++) { 
                free(state.entries[i].title); 
                free(state.entries[i].description); 
            }
            state.count = 0;
            scrollY = 0; targetScrollY = 0;
            atomic_store(&state.loading, true);
            thrd_create(&thread, FetchTask, &state);
            thrd_detach(thread);
        }

        float wheel = GetMouseWheelMove();
        if (wheel != 0) targetScrollY += wheel * 120;

        if (targetScrollY > 0) targetScrollY = 0;
        float maxScroll = -(totalContentH - (sh - 120));
        if (maxScroll > 0) maxScroll = 0;
        if (targetScrollY < maxScroll) targetScrollY = maxScroll;

        scrollY = Lerp(scrollY, targetScrollY, 10.0f * dt);

        BeginDrawing();
        ClearBackground(RAYWHITE);

        // Header
        DrawRectangle(0, 0, sw, 80, WHITE);
        DrawRectangleRec(btn, hov ? BLUE : DARKBLUE);
        DrawText("REFRESH", btn.x + 35, btn.y + 12, 18, WHITE);
        if(atomic_load(&state.loading)) DrawCircle(btn.x + 160, btn.y + 20, 5, RED);
        
        DrawText("CONFLICT MONITOR v3.0", sw - 280, 30, 20, DARKGRAY);
        DrawLine(0, 79, sw, 79, LIGHTGRAY);

        // Content
        BeginScissorMode(0, 80, sw, sh - 80);
            float curY = 100 + scrollY;
            float tempContentH = 0;

            for (int i = 0; i < state.count; i++) {
                float h = DrawNewsEntry(font, &state.entries[i], 40, curY, sw - 80);
                curY += h;
                tempContentH += h;
            }
            totalContentH = tempContentH;

            if (state.count == 0 && !atomic_load(&state.loading)) {
                DrawText("Click REFRESH to fetch latest updates", sw/2 - 150, sh/2, 20, GRAY);
            }
        EndScissorMode();

        EndDrawing();
    }

    CloseWindow();
    curl_global_cleanup();

    for(int i=0; i<state.count; i++) {
        free(state.entries[i].title);
        free(state.entries[i].description);
    }
    return 0;
}
