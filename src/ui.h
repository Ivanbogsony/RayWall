#pragma once
const wchar_t *runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool autorun() {
  wchar_t val[2048];
  DWORD n = sizeof val;
  return RegGetValue(HKEY_CURRENT_USER, runKey, L"FrostWall", RRF_RT_REG_SZ,
                     nullptr, val, &n) == ERROR_SUCCESS &&
         wstring(val) == L"\"" + exe.wstring() + L"\" --startup";
}
void setRun() {
  if (bench)
    return;
  auto v = L"\"" + exe.wstring() + L"\" --startup";
  bool on = autorun();
  auto r = on ? RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"FrostWall")
              : RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"FrostWall", REG_SZ,
                                v.c_str(), DWORD((v.size() + 1) * 2));
  if (r != ERROR_SUCCESS)
    error(L"Windows отклонила изменение автозапуска");
}
namespace UI {
constexpr int width = 746, height = 544;
float scale = 1;
int px(int n) { return int(n * scale + .5f); }
int options = 0, drag = -1;
vector<BYTE> thumb;
BITMAPINFO bmp{};
HFONT fonts[3];
int *sliders[] = {&cfg.snow,    &cfg.wind, &cfg.light,
                  &cfg.flicker, &cfg.warm, &cfg.motion};
wstring names[] = {L"Снег",     L"Ветер",       L"Огни гирлянд",
                   L"Мерцание", L"Тёплый свет", L"Движение"};
int keys[] = {0, 1, 2, 3, 4, 7};
int *partySliders[] = {&cfg.tileSize, &cfg.drift, &cfg.spin, &cfg.neon,
                       &cfg.flakes};
const wchar_t *partyNames[] = {L"Размер", L"Парение", L"Вращение", L"Неон",
                               L"Снег"};
const wchar_t *logos[] = {L"ChatGPT", L"Claude",      L"Gemini",
                          L"Grok",    L"DeepSeek",    L"Qwen",
                          L"Cursor",  L"Antigravity", L"Kimi", L"Бог Сони AI"};
bool partySelected() { return library[selection].id == "vibe"; }
bool planetSelected(){return library[selection].id=="planet";}
const wchar_t *planetNames[]={L"Плашки",L"Парение",L"Звёзды",L"Орбита",L"Водопады",L"Скорость"};
int logoCount() {
  int n = 0;
  for (int i = 0; i < 10; i++)
    if (cfg.models & (1 << i))
      ++n;
  return n;
}
struct Button {
  RECT rect;
  int id;
};
vector<Button> hits;
void refresh() {
  vector<BYTE>().swap(thumb);
  options = 0;
  auto &m = library.at(selection);
  try {
    auto j = readJ(m.dir / "scene.json");
    for (auto &v : j.at("parameters"))
      options |= 1 << indexOf(controls, v.get<string>());
    if (m.preview.empty())
      return;
    int count = 0;
    Image im(m.dir / "preview.png", 640, count);
    auto &b = bmp.bmiHeader;
    b.biSize = sizeof b;
    b.biPlanes = 1;
    b.biBitCount = 32;
    b.biWidth = im.w;
    b.biHeight = -int(im.h);
    thumb.resize(count);
    hr(im.convert->CopyPixels(nullptr, 4 * im.w, count, thumb.data()),
       "Миниатюра");
  } catch (...) {
    thumb.clear();
  }
}
constexpr COLORREF bg = RGB(14, 21, 34), panel = RGB(23, 34, 52),
                   button = RGB(38, 54, 76), text = RGB(231, 241, 255),
                   muted = RGB(166, 187, 214), blue = RGB(122, 203, 255);
RECT rect(int x, int y, int w, int h) {
  return {px(x), px(y), px(x + w), px(y + h)};
}
void fill(HDC dc, RECT r, COLORREF col, int round = 0) {
  SetDCBrushColor(dc, col);
  if (round) {
    RoundRect(dc, r.left, r.top, r.right, r.bottom, px(round), px(round));
  } else
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
void paint(HDC real) {
  HDC dc = CreateCompatibleDC(real);
  HBITMAP buffer = CreateCompatibleBitmap(real, px(width), px(height));
  auto orig = SelectObject(dc, buffer);
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetBkMode(dc, TRANSPARENT);
  hits.clear();
  fill(dc, rect(0, 0, width, height), bg);
  auto label = [&](wstring s, int x, int y, int w, int h, COLORREF c = text,
                   int font = 0, int align = DT_LEFT) {
    auto r = rect(x, y, w, h);
    SelectObject(dc, fonts[font]);
    SetTextColor(dc, c);
    DrawText(dc, s.c_str(), -1, &r,
             DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX |
                 align);
  };
  auto btn = [&](int id, int x, int y, int w, int h, wstring s,
                 bool active = false) {
    auto r = rect(x, y, w, h);
    fill(dc, r, active ? blue : button, 12);
    label(s, x + 4, y, w - 8, h, active ? bg : text, 0, DT_CENTER);
    hits.push_back({r, id});
  };
  label(L"FrostWall", 24, 10, 218, 42, text, 2);
  label(L"2.0 beta", 166, 14, 135, 32, blue, 1);
  label(L"БИБЛИОТЕКА", 26, 55, 180, 25, blue, 1);
  fill(dc, rect(22, 86, 299, 168), panel, 12);
  if (!thumb.empty()) {
    SetStretchBltMode(dc, HALFTONE);
    StretchDIBits(dc, px(22), px(86), px(299), px(168), 0, 0,
                  bmp.bmiHeader.biWidth, -bmp.bmiHeader.biHeight, thumb.data(),
                  &bmp, DIB_RGB_COLORS, SRCCOPY);
  } else
    label(L"Без миниатюры", 24, 145, 294, 39, muted, 0, DT_CENTER);
  btn(1, 22, 263, 299, 36, wide(library[selection].title) + L"   ▾");
  btn(2, 22, 308, 148, 37, L"Применить", true);
  btn(3, 177, 308, 144, 37, L"Просмотр");
  btn(4, 22, 354, 190, 34, L"+  Добавить фон");
  btn(5, 219, 354, 102, 34, L"Папка");
  btn(6, 22, 400, 109, 32, paused ? L"Продолжить" : L"Пауза", paused);
  btn(17, 138, 400, 101, 32, L"Отключить");
  btn(7, 246, 400, 75, 32, L"В трей");
  label(partySelected() ? L"3D-ПЛАШКИ" : L"СЦЕНА", 357, 55, 140, 25, blue, 1);
  btn(16, 499, 47, 225, 31,
      cfg.hardware ? L"Графика · Direct3D 11" : L"Графика · CPU");
  fill(dc, rect(342, 86, 382, 346), panel, 14);
  if (musical(library[selection].id)) {
    label(L"Музыка обоев",357,104,342,30,text,1);
    btn(42,357,146,351,42,soundOf(library[selection].id)?L"Звук включён":L"Звук выключен",soundOf(library[selection].id));
    label(L"Музыка играет в такт движению.",357,203,351,26,muted);
    label(L"При паузе звук останавливается.",357,229,351,26,muted);
    if(library[selection].id=="chess" || library[selection].id=="prism")label(L"HD  ·  1280 × 720",357,300,351,28,blue,1);
    else if(library[selection].id=="ascension")label(L"Full HD  ·  1920 × 1080",357,300,351,28,blue,1);
  } else if (partySelected()) {
    for (int i = 0; i < 5; i++) {
      int y = 95 + 35 * i, v = *partySliders[i],
          pct = i == 0 ? (v - 55) * 160 / 70 : v * 4 / 5;
      label(partyNames[i], 357, y, 120, 26);
      label(to_wstring(v) + L"%", 659, y, 53, 26, muted, 1, DT_RIGHT);
      fill(dc, rect(490, y + 11, 160, 4), button);
      fill(dc, rect(490, y + 11, pct, 4), blue);
      fill(dc, rect(484 + pct, y + 6, 13, 14), blue, 14);
      hits.push_back({rect(482, y, 176, 27), 20 + i});
    }
    btn(30, 357, 272, 205, 30,
        L"Плашки   " + to_wstring(logoCount()) + L" / 10    ▾");
    btn(31, 568, 272, 140, 30, L"Столкновения", cfg.collide);
    btn(32, 357, 308, 105, 29, L"Курсор", cfg.interact);
    btn(33, 468, 308, 125, 29, L"Украшения", cfg.festive);
    btn(34, 599, 308, 109, 29, L"Салюты", cfg.fireworks);
    btn(35, 357, 343, 205, 30, L"До Нового года", cfg.countdown);
    btn(36, 568, 343, 140, 30, L"Сюжет", cfg.story);
  } else {
    for (int i = 0; i < 6; i++)
      if (options & (1 << keys[i])) {
        int y = 101 + i * 38;
        label(planetSelected()?wstring(planetNames[i]):names[i], 357, y, 120, 26);
        int v = planetSelected()?cfg.orbit[i]:*sliders[i];
        label(to_wstring(v) + L"%", 659, y, 53, 26, muted, 1, DT_RIGHT);
        fill(dc, rect(490, y + 11, 160, 4), button);
        fill(dc, rect(490, y + 11, v * 4 / 5, 4), blue);
        fill(dc, rect(484 + v * 4 / 5, y + 6, 13, 14), blue, 14);
        hits.push_back({rect(482, y, 176, 27), 20 + i});
      }
    if(planetSelected()){
      btn(40,357,333,209,35,L"Космический корабль",cfg.pilot);
      btn(41,574,333,134,35,L"Курсор",cfg.tracking);
    }
    if (options & 32)
      btn(8, 357, 333, 209, 35,
          wstring(L"Попугай · ") + activityText[cfg.activity]);
    if (options & 64)
      btn(9, 574, 333, 134, 35, cfg.dance ? L"Танец  ✓" : L"Танец выкл.",
          cfg.dance);
  }
  btn(10, 357, 381, 209, 35, qualityText[cfg.quality]);
  btn(11, 574, 381, 134, 35, cfg.hardware ? L"Предел " + to_wstring(cfg.cap) + L" FPS" : L"CPU · 15 FPS");
  btn(12, 22, 448, 174, 32, L"Автопауза", cfg.automatic);
  btn(13, 204, 448, 172, 32, L"Автозапуск", autorun());
  btn(14, 384, 448, 178, 32, L"Старт в трее", cfg.minimized);
  btn(15, 570, 448, 154, 32, L"Диагностика");
  label(status, 23, 493, 695, 32, muted, 1);
  label(!window     ? L"Закрытие окна свернёт FrostWall в трей"
        : stopped() ? (full && !paused ? L"Автопауза" : L"На паузе")
        : preview   ? L"Предпросмотр"
                    : to_wstring(int(fps + .5)) +
                        L" FPS   ·   Закройте окно, чтобы свернуть в трей",
        245, 14, 477, 32, muted, 1, DT_RIGHT);
  BitBlt(real, 0, 0, px(width), px(height), dc, 0, 0, SRCCOPY);
  SelectObject(dc, orig);
  DeleteObject(buffer);
  DeleteDC(dc);
}
void adjust(int x) {
  if (drag < 0)
    return;
  if(planetSelected()){
    cfg.orbit[drag]=clamp(int((x / scale - 490) * 1.25f),0,200);
  }else if (partySelected() && drag < 5) {
    float u = clamp((x / scale - 490) / 160.f, 0.f, 1.f);
    *partySliders[drag] = int(.5f + (drag == 0 ? 55 + 70 * u : 200 * u));
  } else
    *sliders[drag] = clamp(int((x / scale - 490) * 1.25f), 0, 200);
  dirty = true;
  update();
}
void clicked(int x, int y) {
  int id = 0;
  for (auto &r : hits)
    if (PtInRect(&r.rect, {x, y}))
      id = r.id;
  if (id >= 20 && id < 26) {
    drag = id - 20;
    SetCapture(form);
    adjust(x);
    return;
  }
  switch (id) {
  case 42: toggleSound(library[selection].id); return;
  case 40: cfg.pilot=!cfg.pilot; break;
  case 41: cfg.tracking=!cfg.tracking; break;
  case 30: {
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < 10; i++)
      AppendMenu(menu, (cfg.models & (1 << i)) ? MF_CHECKED : 0, 1 + i,
                 logos[i]);
    AppendMenu(menu, MF_SEPARATOR, 0, 0);
    AppendMenu(menu, 0, 11, L"Показать все");
    POINT p{x, y};
    ClientToScreen(form, &p);
    int item = TrackPopupMenu(menu, TPM_RETURNCMD, p.x, p.y, 0, form, nullptr);
    DestroyMenu(menu);
    if (item == 11)
      cfg.models = 1023;
    else if (item > 0 && item <= 10) {
      int mask = cfg.models ^ (1 << (item - 1));
      if (mask)
        cfg.models = mask;
    }
    break;
  }
  case 31:
    cfg.collide = !cfg.collide;
    break;
  case 32:
    cfg.interact = !cfg.interact;
    break;
  case 33:
    cfg.festive = !cfg.festive;
    break;
  case 34:
    cfg.fireworks = !cfg.fireworks;
    break;
  case 35:
    cfg.countdown = !cfg.countdown;
    break;
  case 36:
    cfg.story = !cfg.story;
    break;
  case 1: {
    HMENU m = CreatePopupMenu();
    for (int i = 0; i < int(library.size()); i++)
      AppendMenu(m, i == selection ? MF_CHECKED : 0, 1 + i,
                 wide(library[i].title).c_str());
    POINT p{x, y};
    ClientToScreen(form, &p);
    int sel = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, form, nullptr);
    DestroyMenu(m);
    if (sel) {
      selection = sel - 1;
      refresh();
    }
    break;
  }
  case 2:
    paused = false;
    play(selection);
    break;
  case 3:
    play(selection, true);
    break;
  case 4:
    chooseFolder();
    break;
  case 5:
    ShellExecuteW(form, L"open", library[selection].dir.c_str(), 0, 0, SW_SHOW);
    break;
  case 6:
    if (window)
      toggle();
    break;
  case 7:
    if (registered)
      DestroyWindow(form);
    else
      error(L"Значок в трее недоступен. Оставьте окно открытым.");
    break;
  case 17:
    disableWallpaper();
    break;
  case 8:
    cfg.activity = (cfg.activity + 1) % 3;
    break;
  case 9:
    cfg.dance = !cfg.dance;
    break;
  case 10:
    cfg.quality = (cfg.quality + 1) % 3;
    if(movie && movie->rate!=(rate()>30?60:30)) { for(int i=0;i<int(library.size());++i) if(scene && library[i].id==scene->info.id){play(i,preview);break;} }
    break;
  case 11:
    if(!cfg.hardware) break;
    cfg.cap = cfg.cap == 60 ? 24 : cfg.cap == 24 ? 30 : 60;
    if(movie && movie->rate!=(rate()>30?60:30)) { for(int i=0;i<int(library.size());++i) if(scene && library[i].id==scene->info.id){play(i,preview);break;} }
    break;
  case 12:
    cfg.automatic = !cfg.automatic;
    break;
  case 13:
    setRun();
    break;
  case 14:
    cfg.minimized = !cfg.minimized;
    break;
  case 16: {
    cfg.hardware = !cfg.hardware;
    if (window) {
      bool p = preview;
      releaseFrame();
      if (!play(p ? selection : current(), p)) {
        cfg.hardware = !cfg.hardware;
        if (cfg.applied)
          play(current());
      }
    }
    break;
  }
  case 15: {
    PROCESS_MEMORY_COUNTERS_EX p = {};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&p,
                         sizeof p);
    wostringstream msg;
    msg << L"FrostWall 2.0 beta x64\n"
        << (preview ? L"Предпросмотр"
            : DesktopHost::valid(shell, window)
                ? (shell.raised ? L"Рабочий стол · Progman / Layered"
                                : L"Рабочий стол · WorkerW")
                : L"Нет подключения к рабочему столу")
        << L"\n"
        << (gpu ? gpu->adapter : L"Обои не запущены") << L"\nРабочий набор: "
        << p.WorkingSetSize << L" байт\nPrivate Bytes: " << p.PrivateUsage
        << L" байт\nЧастота: " << fixed << setprecision(1) << fps << L" FPS\n"
        << root.wstring();
    MessageBoxW(form, msg.str().c_str(), L"Диагностика", MB_OK);
    break;
  }
  }
  dirty = true;
  save();
  update();
}
LRESULT CALLBACK proc(HWND h, UINT u, WPARAM w, LPARAM l) {
  switch (u) {
  case WM_CREATE:
    for (int i = 0; i < 3; i++)
      fonts[i] =
          CreateFont(-px(i == 2   ? 26
                         : i == 1 ? 13
                                  : 15),
                     0, 0, 0, i == 2 ? 700 : 500, FALSE, FALSE, FALSE,
                     DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    auto dc = BeginPaint(h, &ps);
    paint(dc);
    EndPaint(h, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_LBUTTONDOWN:
    clicked(LOWORD(l), HIWORD(l));
    return 0;
  case WM_MOUSEMOVE:
    if (w & MK_LBUTTON)
      adjust(short(LOWORD(l)));
    return 0;
  case WM_LBUTTONUP:
    if (drag >= 0) {
      drag = -1;
      ReleaseCapture();
      save();
    }
    return 0;
  case WM_CAPTURECHANGED:
    drag = -1;
    break;
  case WM_DROPFILES: {
    wchar_t path[32768];
    auto drop = (HDROP)w;
    if (DragQueryFile(drop, 0, path, 32768))
      importFolder(path);
    DragFinish(drop);
    return 0;
  }
  case WM_CLOSE:
    DestroyWindow(h);
    return 0;
  case WM_DESTROY:
    for (auto f : fonts)
      DeleteObject(f);
    vector<BYTE>().swap(thumb);
    form = nullptr;
    return 0;
  }
  return DefWindowProc(h, u, w, l);
}
} // namespace UI
void refreshList() {
  if (form) {
    UI::refresh();
    update();
  }
}
void openForm() {
  if (!form) {
    UI::scale = min(GetDpiForSystem() / 96.f,
                    (GetSystemMetrics(SM_CYSCREEN) - 100) / float(UI::height));
    UI::refresh();
    RECT r = UI::rect(0, 0, UI::width, UI::height);
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectExForDpi(&r, style, FALSE, WS_EX_ACCEPTFILES,
                             GetDpiForSystem());
    form =
        CreateWindowExW(WS_EX_ACCEPTFILES, L"FW.Options", L"FrostWall", style,
                        (GetSystemMetrics(SM_CXSCREEN) - r.right + r.left) / 2,
                        (GetSystemMetrics(SM_CYSCREEN) - r.bottom + r.top) / 2,
                        r.right - r.left, r.bottom - r.top, 0, 0, inst, 0);
    BOOL yes = 1;
    DwmSetWindowAttribute(form, 20, &yes, sizeof yes);
    DragAcceptFiles(form, TRUE);
  }
  ShowWindow(form, SW_RESTORE);
  SetForegroundWindow(form);
  UpdateWindow(form);
}





