/* A plugin's own X11 view in one colour (0x13a7c4), for the test plugins built with -DLYNX_TEST_VIEW (round 192a, issue #567):
 * LYNX --viewsizetest opens the same view as VST3, CLAP, VST2 and LV2 and compares its size. Xlib is looked up at run time.
 * Its window is named "LYNX test view"; a test that names it "LYNX test view 600x300" asks the plugin to take that size by
 * itself, as when the user pulls the plugin's own handle: view_asked() gives it once, and the plugin tells its host.
 * LYNX_TEST_VIEW_KIND=fixed: the user may not resize it. greedy: it asks for twice the size it has, again and again. swing: for
 * one of two ordinary sizes, in turn. handoff (VST3 only): see lynx_test_crash_vst3.cpp. */
#ifndef LYNX_TEST_VIEW_H
#define LYNX_TEST_VIEW_H
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { void* xlib; void* display; unsigned long window; int w, h; } TestView;

static int view_is (const char* kind) { const char* k = getenv ("LYNX_TEST_VIEW_KIND"); return k != NULL && strcmp (k, kind) == 0; }
static void* view_symbol (TestView* v, const char* name) { return v->xlib != NULL ? dlsym (v->xlib, name) : NULL; }
static void view_sync (TestView* v)
{
    int (*sync) (void*, int) = (int (*) (void*, int)) view_symbol (v, "XSync");
    if (sync != NULL) sync (v->display, 0);
}
static void view_name (TestView* v)
{
    int (*store) (void*, unsigned long, const char*) = (int (*) (void*, unsigned long, const char*)) view_symbol (v, "XStoreName");
    if (store != NULL) store (v->display, v->window, "LYNX test view");
}
static int view_open (TestView* v, unsigned long parent, int w, int h)
{
    memset (v, 0, sizeof (*v));
    v->xlib = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    void* (*open) (const char*) = (void* (*) (const char*)) view_symbol (v, "XOpenDisplay");
    unsigned long (*create) (void*, unsigned long, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long)
        = (unsigned long (*) (void*, unsigned long, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long)) view_symbol (v, "XCreateSimpleWindow");
    int (*map) (void*, unsigned long) = (int (*) (void*, unsigned long)) view_symbol (v, "XMapWindow");
    if (open == NULL || create == NULL || map == NULL || parent == 0 || (v->display = open (NULL)) == NULL) return 0;
    v->window = create (v->display, parent, 0, 0, (unsigned) w, (unsigned) h, 0, 0, 0x13a7c4);
    v->w = w; v->h = h;
    view_name (v);
    map (v->display, v->window);
    view_sync (v); /* (the server has the window before the host asks for its size) */
    return 1;
}
static void view_size (TestView* v, int w, int h)
{
    int (*resize) (void*, unsigned long, unsigned, unsigned) = (int (*) (void*, unsigned long, unsigned, unsigned)) view_symbol (v, "XResizeWindow");
    v->w = w; v->h = h;
    if (v->window == 0 || resize == NULL || w <= 0 || h <= 0) return;
    if (w > 30000) w = 30000; /* (X refuses more) */
    if (h > 30000) h = 30000;
    resize (v->display, v->window, (unsigned) w, (unsigned) h);
    view_sync (v);
}
static int view_asked (TestView* v, int* w, int* h)
{
    int (*fetch) (void*, unsigned long, char**) = (int (*) (void*, unsigned long, char**)) view_symbol (v, "XFetchName");
    int (*release) (void*) = (int (*) (void*)) view_symbol (v, "XFree");
    char* name = NULL;
    int asked = 0;
    if (v->window == 0 || fetch == NULL || release == NULL) return 0;
    if (view_is ("greedy"))
    {
        *w = v->w > 30000 ? 60000 : 2 * v->w;
        *h = v->h > 30000 ? 60000 : 2 * v->h;
        return 1;
    }
    if (view_is ("swing"))
    {
        *w = v->w == 300 ? 340 : 300;
        *h = v->w == 300 ? 220 : 200;
        return 1;
    }
    if (fetch (v->display, v->window, &name) != 0 && name != NULL)
        asked = sscanf (name, "LYNX test view %dx%d", w, h) == 2;
    if (name != NULL) release (name);
    if (asked) view_name (v);
    return asked;
}
static void view_close (TestView* v)
{
    int (*destroy) (void*, unsigned long) = (int (*) (void*, unsigned long)) view_symbol (v, "XDestroyWindow");
    int (*close) (void*) = (int (*) (void*)) view_symbol (v, "XCloseDisplay");
    if (destroy != NULL && v->window != 0) destroy (v->display, v->window);
    if (close != NULL && v->display != NULL) close (v->display);
    v->window = 0;
    v->display = NULL;
}
#endif
