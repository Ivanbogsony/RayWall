#pragma once
#include "json.hpp"
#include <bits/stdc++.h>
#include <fcntl.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>
#include <spawn.h>
#include <sys/wait.h>
#undef Status
#undef None
#undef Success
#undef BadValue
using namespace std;
using UINT = unsigned;
using BYTE = unsigned char;
using DWORD = uint32_t;
using HWND = GtkWidget *;
using HDC = cairo_t *;
using COLORREF = unsigned;
struct RECT {
  int left, top, right, bottom;
};
struct POINT {
  int x, y;
};
struct BITMAPINFO {
  struct Header {
    int biWidth, biHeight, biSize, biPlanes, biBitCount;
  } bmiHeader{};
};
bool GetCursorPos(POINT *p) {
  auto d = gdk_display_get_default();
  if (!d)
    return false;
  gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(d)),
                          nullptr, &p->x, &p->y);
  return true;
}
void ScreenToClient(HWND win, POINT &p) {
  int x = 0, y = 0;
  gdk_window_get_origin(gtk_widget_get_window(win), &x, &y);
  p.x -= x;
  p.y -= y;
}
void ScreenToClient(HWND win, POINT *p) { ScreenToClient(win, *p); }
bool GetClientRect(HWND win, RECT *r) {
  r->right = gtk_widget_get_allocated_width(win);
  r->bottom = gtk_widget_get_allocated_height(win);
  return true;
}
int MulDiv(int x, int a, int b) { return int(double(x) * a / b); }
void localtime_s(tm *out, time_t *t) { localtime_r(t, out); }
wstring wide(string s) {
  return wstring_convert<codecvt_utf8<wchar_t>>{}.from_bytes(s);
}
string utf(wstring s) {
  return wstring_convert<codecvt_utf8<wchar_t>>{}.to_bytes(s);
}
constexpr unsigned RGB(int r, int g, int b) { return r | (g << 8) | (b << 16); }
