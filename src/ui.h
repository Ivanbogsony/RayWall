#pragma once

#ifdef _WIN32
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

#else

#endif
namespace UI {
constexpr int width = 1120, height = 756;
float scale = 1;
int px(int n) { return int(n * scale + .5f); }
int options = 0, drag = -1;
int destination=-1;
int targetScreen(){
  if(GetSystemMetrics(SM_CMONITORS)<2)return 1;
  if(destination>=0)return destination;
  return cfg.dual&&cfg.secondId.empty()?0:1;
}
wstring assignments(){
  auto title=[](const string& id)->wstring{
    for(const auto& item:library)if(item.id==id)return wide(item.title);
    return L"—";
  };
  if(!cfg.applied)return L"Обои выключены";
  auto first=title(cfg.id);
  if(!cfg.dual)return L"1  ·  "+first+L"      2  ·  Выкл.";
  if(cfg.secondId.empty())return L"Оба монитора  ·  "+first;
  return L"1  ·  "+first+L"      2  ·  "+title(cfg.secondId);
}
void applyTarget(){
  paused=false;
  if(GetSystemMetrics(SM_CMONITORS)<2){play(selection);return;}
  const int dest=targetScreen();
  const auto saved=cfg;
  int primary=current();
  if(dest==0){cfg.dual=true;cfg.secondId.clear();}
  if(dest==1&&cfg.dual&&cfg.secondId.empty())cfg.secondId=library[primary].id;
  if(dest==2){cfg.dual=true;cfg.secondId=library[selection].id;}
  rebuild=true;
  bool ok=play(dest==2?primary:selection);
  if(ok&&cfg.dual){
    ok=mirror&&DesktopHost::valid(shell,mirror)&&
       (cfg.secondId.empty()||cfg.secondId==cfg.id||secondScene!=nullptr);
  }
  if(!ok){
    cfg=saved;rebuild=true;
    if(saved.applied)play(primary,false,true);else releaseFrame();
    save();status=L"Не удалось назначить обои. Проверьте подключение мониторов.";update();return;
  }
  status=assignments();update();
}
bool candySelected(){return library[selection].id=="tinsel";}
const wchar_t *holidayNames[]={L"Снег",L"Ветер",L"Гирлянда",L"Мерцание"};
vector<BYTE> thumb;
BITMAPINFO bmp{};
#ifdef _WIN32
HFONT fonts[4];
#endif
wstring description;
int offsetX = 0, offsetY = 0;
int *sliders[] = {&cfg.snow,    &cfg.wind, &cfg.light,
                  &cfg.flicker, &cfg.warm, &cfg.motion};
wstring names[] = {L"Снег",     L"Ветер",       L"Огни гирлянд",
                   L"Мерцание", L"Тёплый свет", L"Движение"};
int keys[] = {0, 1, 2, 3, 4, 7};
int *partySliders[] = {&cfg.tileSize, &cfg.drift, &cfg.spin, &cfg.neon,
                       &cfg.flakes};
const wchar_t *partyNames[] = {L"Размер", L"Парение", L"Вращение", L"Неон",
                               L"Снег"};
const wchar_t *logos[] = {L"ChatGPT",  L"Claude",     L"Gemini", L"Grok",
                          L"DeepSeek", L"Qwen",       L"Cursor", L"Antigravity",
                          L"Kimi",     L"Бог Сони AI"};
bool partySelected() { return library[selection].id == "vibe"; }
bool planetSelected() { return library[selection].id == "planet"; }
const wchar_t *planetNames[] = {L"Плашки", L"Парение",  L"Звёзды",
                                L"Орбита", L"Водопады", L"Скорость"};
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
#include "live.h"
void refresh() {
  stopLive();
  live.due = now() + .13;
  vector<BYTE>().swap(thumb);
  options = 0;
  auto &m = library.at(selection);
  description.clear();
  try {
    description =
        wide(str(readJ(m.dir / "manifest.json", 32768), "description"));
  } catch (...) {
  }
  try {
    auto j = readJ(m.dir / "scene.json");
    if (j.contains("parameters"))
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

#ifdef _WIN32
    hr(im.convert->CopyPixels(nullptr, 4 * im.w, count, thumb.data()),
       "Миниатюра");

#else
    Image::copy(im.pic, im.w, im.h, thumb.data());
#endif
  } catch (...) {
    thumb.clear();
  }
}
int tab = 0, page = 0, hover = 0;
double started = 0;
int chosen = 0;
double ease = 1, lastPaint = 0;
array<double, 256> motion{};
#ifdef _WIN32
HBITMAP prior = nullptr;
#else
cairo_surface_t *prior = nullptr;
#endif
const wchar_t *categories[] = {L"Все",    L"Нейросети", L"Новый год",
                               L"Космос", L"Эдиты",     L"Интерактив",L"Мои"};
bool matches(const string &id, int n) {
  switch (n) {
  case 6: return any_of(library.begin(),library.end(),[&](auto& it){return it.id==id&&it.custom;});
  case 5:
    return isSpecial(id);
  case 1:
    return id == "launch" || id == "vibe" || id == "planet";
  case 2:
    return id == "vibe" || id == "winter" || id == "tinsel";
  case 3:
    return id == "alien" || id == "alienbeat" || id == "planet";
  case 4:
    return movieFrames(id) != 0;
  default:
    return true;
  }
}
vector<int> filtered() {
  vector<int> out;
  for (int i = 0; i < int(library.size()); ++i)
    if (matches(library[i].id, tab))
      out.push_back(i);
  return out;
}
constexpr COLORREF bg = RGB(11, 14, 19), panel = RGB(22, 27, 36),
                   button = RGB(34, 43, 56), text = RGB(231, 241, 255),
                   muted = RGB(166, 187, 214), blue = RGB(101, 227, 246);
RECT rect(int x, int y, int w, int h) {
  x += offsetX;
  y += offsetY;
  return {px(x), px(y), px(x + w), px(y + h)};
}
#ifdef _WIN32
void fill(HDC dc, RECT r, COLORREF col, int round = 0) {
  SetDCBrushColor(dc, col);
  if (round) {
    RoundRect(dc, r.left, r.top, r.right, r.bottom, px(round), px(round));
  } else
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
#endif
#include "draw.h"
#include "game.h"

#ifdef _WIN32
void finish() {
  if (prior)
    DeleteObject(prior);
  prior = nullptr;
  if (form)
    KillTimer(form, 71);
}
void transition() {
  finish();
  BOOL animate = TRUE;
  SystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
  if (!form || !animate || IsIconic(form))
    return;
  HDC src = GetDC(form), tmp = CreateCompatibleDC(src);
  prior = CreateCompatibleBitmap(src, px(width), px(height));
  if (prior) {
    auto old = SelectObject(tmp, prior);
    BitBlt(tmp, 0, 0, px(width), px(height), src, 0, 0, SRCCOPY);
    SelectObject(tmp, old);
  }
  DeleteDC(tmp);
  ReleaseDC(form, src);
  started = now();
  if (prior && !SetTimer(form, 71, 15, nullptr))
    finish();
}

#else
void finish() {
  if (prior)
    cairo_surface_destroy(prior);
  prior = nullptr;
}
void transition() {
  finish();
  started = now();
  if (form && gtk_widget_get_realized(form)) {
    auto *win = gtk_widget_get_window(form);
    auto pic = gdk_pixbuf_get_from_window(win, 0, 0, px(width), px(height));
    if (pic) {
      prior = gdk_cairo_surface_create_from_pixbuf(pic, 1, nullptr);
      g_object_unref(pic);
    }
  }
}
#endif
struct Card {
  BITMAPINFO info{};
  vector<BYTE> data;
  void load(const Manifest &item) {
    if (item.preview.empty())
      return;
    try {
      int count = 0;
      Image im(item.dir / "preview.png", 640, count);
      data.resize(192 * 108 * 4);
      scaleImage(im, 192, 108, data.data());
    } catch (...) {
      data.clear();
    }
  }
};
map<int, Card> cards;
void selectItem(int i) {
  if (i < 0 || i >= int(library.size()))
    return;
  transition();
  selection = i;
  refresh();
  started = now();
  hover = 0;
  update();
}
void step(int amount) {
  auto list = filtered();
  int n = int(list.size());
  if (!n)
    return;
  int i = int(find(list.begin(), list.end(), selection) - list.begin());
  selectItem(list[(i + amount + n) % n]);
}
void drawUI(HDC dc) {
  auto t = now();
  double dt = clamp(t - lastPaint, 0., .08);
  lastPaint = t;
  ease = 1 - pow(1 - clamp((t - started) / .30, 0., 1.), 3.);
  for (int i = 0; i < 256; i++)
    motion[i] += ((hover == i ? 1. : 0.) - motion[i]) * (1 - exp(-dt * 20));
  hits.clear();
  backdrop(dc, t, gameOpen);
  auto label = [&](wstring s, int x, int y, int w, int h, COLORREF c = text,
                   int font = 0, int align = DT_LEFT) {
    writeText(dc, rect(x, y, w, h), s, c, font, align);
  };
  auto btn = [&](int id, int x, int y, int w, int h, wstring s,
                 bool active = false) {
    double over = motion[id];
    auto r = rect(x, y - int(over * 2), w, h);
    COLORREF base = active ? blue : RGB(34, 58, 81);
    fill(dc, r, mix(active ? text : RGB(68, 99, 124), text, .35 * over),
         min(h, 26));
    auto inner = r;
    inner.left++;
    inner.top++;
    inner.bottom--;
    inner.right--;
    fill(dc, inner, mix(base, active ? text : RGB(60, 102, 124), over * .54),
         min(h, 26));
    auto line = rect(x + 12, y + 1 - int(over * 2), max(1, w - 24), 1);
    fill(dc, line, mix(base, text, active ? .68 : .22 + over * .32));
    writeText(dc, r, s, active ? bg : text, id == 2 ? 3 : 0, DT_CENTER);
    hits.push_back({rect(x, y, w, h), id});
  };
  if (gameOpen) {
    game.draw(dc, label, btn);
    return;
  }
  auto &item = library[selection];
  auto list = filtered();
  int pos = int(find(list.begin(), list.end(), selection) - list.begin());
  int first = clamp(pos - 2, 0, max(0, int(list.size()) - 5));
  label(L"❄", 25, 18, 42, 49, blue, 2, DT_CENTER);
  label(L"FrostWall", 75, 19, 152, 48, text, 2);
  label(L"ЗИМА   /   2.2", 230, 21, 130, 45, blue, 1);
  btn(97,356,24,142,38,L"Папка обоев");
  btn(80, 506, 24, 186, 38, L"★  Игра с Лучиком");
  btn(4, 696, 24, 173, 38, L"＋  Добавить фон");
  btn(50, 880, 23, 48, 40, L"", page != 0);
  // Gear glyph drawn in geometry so it does not depend on symbol fonts.
  int gy = 43 - int(motion[50] * 2);
  for (int i = 0; i < 8; i++) {
    double a = i * .785398 + motion[50] * .62;
    fill(dc, rect(902 + int(cos(a) * 10), gy - 2 + int(sin(a) * 10), 5, 5),
         page ? bg : text, 3);
  }
  fill(dc, rect(895, gy - 9, 19, 19), page ? bg : text, 19);
  fill(dc, rect(900, gy - 4, 9, 9), page ? blue : button, 9);
#ifdef _WIN32
  btn(7, 939, 24, 153, 38, L"Свернуть в трей");
#else
  btn(7, 939, 24, 153, 38, L"Свернуть");
#endif
  label(item.id == "launch"    ? L"BETA   /   ЯРЛЫКИ"
        : movieFrames(item.id) ? L"ВИДЕООБОИ"
                               : L"ЖИВАЯ СЦЕНА",
        44, 108, 264, 25, blue, 1);
  writeText(dc, rect(43, 145, 266, 106), wide(item.title), text, 2, DT_LEFT,
            true);
  writeText(dc, rect(44, 250, 265, 85), description,
            item.id == "launch" ? RGB(255, 209, 129) : muted, 0, DT_LEFT, true);
  if(GetSystemMetrics(SM_CMONITORS)>1){
   int dest=targetScreen();
   btn(94,43,340,91,34,L"Экран 1",dest==1);
   btn(95,139,340,91,34,L"Экран 2",dest==2);
   btn(96,235,340,73,34,L"Оба",dest==0);
  }else label(!window ? L"Обои выключены"
        : stopped()
            ? L"На паузе"
            : L"На рабочем столе  ·  " + to_wstring(int(fps + .5)) + L" FPS",
        44, 342, 270, 29, muted, 1);
  btn(2, 43, 382, 265, 54, L"Применить обои", true);
  btn(6, 43, 449, 147, 40, paused ? L"Продолжить" : L"Пауза", paused);
  btn(5, 199, 449, 109, 40, L"Папка");
  auto hero = rect(328, 87, 752, 423);
  if (auto p = live.pixels())
    raster(dc, hero, p, 512, 288, 18);
  else if (!thumb.empty())
    raster(dc, hero, thumb.data(), bmp.bmiHeader.biWidth,
           -bmp.bmiHeader.biHeight, 18);
  else
    fill(dc, hero, panel, 30);
  fill(dc, rect(342, 101, 171, 29), bg, 26);
  label(live.pixels() ? L"●   АВТОПРОСМОТР" : L"МИНИАТЮРА", 342, 101, 171, 29,
        blue, 1, DT_CENTER);
#ifdef _WIN32
  btn(3, 906, 457, 155, 37, L"Открыть в окне");
#endif
  if (page) {
    hits.erase(
        remove_if(hits.begin(), hits.end(), [](auto b) { return b.id == 3; }),
        hits.end());
    int slide = int(44 * (1 - ease));
    offsetX = slide;
    fill(dc, rect(698, 86, 390, 426), RGB(115, 170, 190), 32);
    fill(dc, rect(699, 87, 388, 424), RGB(15, 34, 55), 32);
    frost(dc, live.pixels(), slide);
    btn(54, 713, 100, 99, 35, L"Обои", page == 1);
    btn(55, 820, 100, 139, 35, L"Программа", page == 2);
    btn(52, 967, 100, 107, 35, L"Готово");
    if (page == 2) {
#ifdef _WIN32
      btn(16, 719, 151, 348, 39,
          cfg.hardware ? L"Графика  ·  Direct3D 11" : L"Графика  ·  CPU");
      btn(53, 719, 200, 348, 39,
          !cfg.hardware ? L"Разрешение  ·  CPU"
          : cfg.ultra   ? L"Разрешение  ·  4K UHD"
                        : L"Разрешение  ·  По экрану",
          cfg.hardware && cfg.ultra);
      btn(13, 719, 298, 169, 39, L"Автозапуск", autorun());
      btn(14, 898, 298, 169, 39, L"Старт в трее", cfg.minimized);
      btn(15, 719, 347, 348, 39, L"Диагностика");
#else
      label(L"Linux  ·  X11   /   CPU", 719, 156, 350, 34, blue, 3);
      btn(53, 719, 200, 348, 39,
          cfg.ultra ? L"Рендер  ·  до 4K" : L"Рендер  ·  экономичный",
          cfg.ultra);
      label(L"Живой фон требует свободного слоя", 720, 308, 350, 27, muted);
      label(L"рабочего стола в сеансе X11.", 720, 337, 350, 27, muted);
#endif
      btn(12, 719, 249, 348, 39, L"Автопауза в приложениях", cfg.automatic);
      btn(17, 719, 407, 348, 43, L"Отключить обои");
    } else {
      offsetX = 354 + slide;
      offsetY = 55;
      if (item.id == "launch") {
        label(L"BETA   ·   Работа может быть нестабильной", 361, 95, 355, 25,
              RGB(255, 201, 122), 1);
        for (int i = 0; i < 9; i++) {
          btn(82 + i, 361 + i % 3 * 119, 129 + i / 3 * 54, 113, 44, namesAI[i],
              chosen == i);
        }
        label(apps[chosen].empty() ? L"Приложение не выбрано"
                                   : wide(apps[chosen]),
              361, 291, 351, 26, muted, 1);
        btn(91, 361, 322, 209, 42, L"Выбрать приложение", true);
        btn(92, 579, 322, 133, 42, L"Сбросить");
        label(L"Двойной щелчок по значку на рабочем столе", 361, 385, 355, 30,
              muted, 1);
      } else {
        if (item.id == "cava") {
          label(L"Полярный звук", 361, 108, 350, 41, text, 3);
          label(bars.state, 361, 166, 350, 37, blue);
          label(L"Спектр реагирует на системный звук.", 361, 222, 352, 32,
                muted);
          label(L"В галерее работает демонстрация.", 361, 254, 352, 32, muted);
        } else if (!musical(item.id) && !partySelected() && !options)
          label(L"Для сцены доступны качество и FPS", 357, 145, 351, 42, muted);
        if (musical(library[selection].id)) {
          label(L"Музыка обоев", 357, 104, 342, 30, text, 1);
          btn(42, 357, 146, 351, 42,
              soundOf(library[selection].id) ? L"Звук включён"
                                             : L"Звук выключен",
              soundOf(library[selection].id));
          label(L"Музыка играет в такт движению.", 357, 203, 351, 26, muted);
          label(L"При паузе звук останавливается.", 357, 229, 351, 26, muted);
          if (library[selection].id == "chess" ||
              library[selection].id == "prism")
            label(L"HD  ·  1280 × 720", 357, 300, 351, 28, blue, 1);
          else if (library[selection].id == "ascension")
            label(L"Full HD  ·  1920 × 1080", 357, 300, 351, 28, blue, 1);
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
            if ((!candySelected()||i<4)&&(options & (1 << keys[i]))) {
              int y = 101 + i * 38;
              label(candySelected()?wstring(holidayNames[i]):planetSelected() ? wstring(planetNames[i]) : names[i], 357,
                    y, 120, 26);
              int v = candySelected()?cfg.holiday[i]:planetSelected() ? cfg.orbit[i] : *sliders[i];
              label(to_wstring(v) + L"%", 659, y, 53, 26, muted, 1, DT_RIGHT);
              fill(dc, rect(490, y + 11, 160, 4), button);
              fill(dc, rect(490, y + 11, v * 4 / 5, 4), blue);
              fill(dc, rect(484 + v * 4 / 5, y + 6, 13, 14), blue, 14);
              hits.push_back({rect(482, y, 176, 27), 20 + i});
            }
          if(candySelected()){
           btn(43,357,333,209,35,L"Следить за курсором",cfg.candyLook);
           btn(44,574,333,134,35,L"Сюжет",cfg.antics);
          }
          if (planetSelected()) {
            btn(40, 357, 333, 209, 35, L"Космический корабль", cfg.pilot);
            btn(41, 574, 333, 134, 35, L"Курсор", cfg.tracking);
          }
          if (options & 32)
            btn(8, 357, 333, 209, 35,
                wstring(L"Попугай · ") + activityText[cfg.activity]);
          if (options & 64)
            btn(9, 574, 333, 134, 35, cfg.dance ? L"Танец  ✓" : L"Танец выкл.",
                cfg.dance);
        }
        btn(10, 357, 381, 209, 35, qualityText[cfg.quality]);
#ifndef _WIN32
        btn(11, 574, 381, 134, 35,
            L"Предел " +
                to_wstring(
                    min(cfg.cap, array<int, 3>{15, 24, 30}[cfg.quality])) +
                L" FPS");
#else
        btn(11, 574, 381, 134, 35,
            cfg.hardware ? L"Предел " + to_wstring(cfg.cap) + L" FPS"
                         : L"CPU · 15 FPS");
#endif
      }
    }
    offsetX = offsetY = 0;
  }
  label(L"Коллекция", 41, 547, 175, 40, text, 3);
  int x = 201;
  int widths[] = {55, 112, 103, 85, 74, 108, 61};
  for (int n = 0; n < 7; n++) {
    btn(60 + n, x, 552, widths[n], 32, categories[n], tab == n);
    x += widths[n] + 8;
  }
  label(to_wstring(pos + 1) + L" / " + to_wstring(list.size()), 891, 548, 85,
        40, muted, 0, DT_CENTER);
  btn(70, 986, 550, 40, 36, L"❮");
  btn(71, 1035, 550, 40, 36, L"❯");
  auto end = list.begin() + min(first + 5, int(list.size()));
  for (auto it = cards.begin(); it != cards.end();)
    if (find(list.begin() + first, end, it->first) == end)
      it = cards.erase(it);
    else
      ++it;
  for (int i = first; i < min(first + 5, int(list.size())); ++i) {
    int index = list[i], left = 41 + 210 * (i - first), id = 100 + index;
    bool active = index == selection;
    auto &m = library[index];
    auto [it, added] = cards.try_emplace(index);
    auto &card = it->second;
    if (added)
      card.load(m);
    int y = 598 - int(4 * motion[id]) - int(active ? 3 * ease : 0);
    fill(dc, rect(left, y, 198, 103),
         active ? blue : mix(button, muted, motion[id]), 22);
    if (!card.data.empty())
      raster(dc, rect(left + 2, y + 2, 194, 99), card.data.data(), 192, 108,
             10);
    label(wide(m.title), left + 1, 701, 196, 26, active ? blue : text, 1);
    hits.push_back({rect(left, 590, 198, 139), id});
  }
  label(status, 35, 731, 730, 24, muted, 1);
  label(L"←   →    Листать     ·     Esc    Назад", 772, 731, 310, 24, muted, 1,
        DT_RIGHT);
}
void paint(HDC real) {
#ifdef _WIN32
  HDC dc = CreateCompatibleDC(real);
  HBITMAP buffer = CreateCompatibleBitmap(real, px(width), px(height));
  auto orig = SelectObject(dc, buffer);
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetBkMode(dc, TRANSPARENT);
#else
  HDC dc = real;
#endif
  drawUI(dc);
#ifdef _WIN32
  if (prior) {
    double t = clamp((now() - started) / .30, 0., 1.);
    if (t >= 1)
      finish();
    else {
      HDC old = CreateCompatibleDC(real);
      auto saved = SelectObject(old, prior);
      BYTE alpha = BYTE(255 * (1 - t * t * (3 - 2 * t)));
      AlphaBlend(dc, 0, 0, px(width), px(height), old, 0, 0, px(width),
                 px(height), {AC_SRC_OVER, 0, alpha, 0});
      SelectObject(old, saved);
      DeleteDC(old);
    }
  }
  BitBlt(real, 0, 0, px(width), px(height), dc, 0, 0, SRCCOPY);
  SelectObject(dc, orig);
  DeleteObject(buffer);
  DeleteDC(dc);
#else
  if (prior) {
    if (ease >= 1)
      finish();
    else {
      cairo_set_source_surface(dc, prior, 0, 0);
      cairo_paint_with_alpha(dc, 1 - ease);
    }
  }
#endif
}
void releaseUI() {
  finish();
  cards.clear();
  stopLive();
  bird.clear();
  vector<UINT>().swap(sky);
  vector<BYTE>().swap(thumb);
}
void switchGame() {
  transition();
  gameOpen = !gameOpen;
  page = 0;
  hover = 0;
  if (gameOpen) {
    try {
      bird.load();
      game.reset();
      cards.clear();
      stopLive();
      vector<BYTE>().swap(thumb);
    } catch (...) {
      gameOpen = false;
      bird.clear();
      error(L"Не удалось загрузить попугая");
    }
  } else {
    bird.clear();
    refresh();
    dirty = true;
  }
  update();
}
void tick() {
  double t = now();
  // Animate interaction at display cadence, idle previews at their own cadence.
  static double nextPaint = 0;
  bool moving = false;
  for (int i = 1; i < 256; i++)
    if (abs(motion[i] - (i == hover)) > .02) {
      moving = true;
      break;
    }
  if (!gameOpen && !moving && !prior && t < nextPaint)
    return;
  nextPaint = t + .033;
  if (gameOpen)
    game.tick(t);
  else
    live.tick(t);
  update();
}
void moveMouse(int x, int y) {
  if (gameOpen && game.mode == 1)
    game.goal = clamp(x / scale, 91.f, 1029.f);
  int id = 0;
  for (auto &b : hits)
    if (x >= b.rect.left && x < b.rect.right && y >= b.rect.top &&
        y < b.rect.bottom)
      id = b.id;
  if (hover != id) {
    hover = id;
    update();
  }
}
void key(int k, bool down) {
  if (drag >= 0)
    return;
  if (gameOpen) {
    if (k == 37)
      game.left = down;
    if (k == 39)
      game.right = down;
    if (down && k == 32)
      game.toggle();
    if (down && k == 27) {
      if (game.mode == 1)
        game.toggle();
      else
        switchGame();
    }
  } else if (down) {
    if (k == 37 || k == 39)
      step(k == 37 ? -1 : 1);
    if (k == 27 && page) {
      transition();
      page = 0;
      update();
    }
  }
}
void adjust(int x) {
  if (drag < 0)
    return;
  if(candySelected()&&drag<4)cfg.holiday[drag]=clamp(int((x/scale-844)*1.25f),0,200);
  else if (planetSelected()) {
    cfg.orbit[drag] = clamp(int((x / scale - 844) * 1.25f), 0, 200);
  } else if (partySelected() && drag < 5) {
    float u = clamp((x / scale - 844) / 160.f, 0.f, 1.f);
    *partySliders[drag] = int(.5f + (drag == 0 ? 55 + 70 * u : 200 * u));
  } else
    *sliders[drag] = clamp(int((x / scale - 844) * 1.25f), 0, 200);
  dirty = true;
  update();
}
void clicked(int x, int y) {
  int id = 0;
  for (auto &r : hits)
    if (x >= r.rect.left && x < r.rect.right && y >= r.rect.top &&
        y < r.rect.bottom)
      id = r.id;
  if (!id || drag >= 0)
    return;
  if (id >= 100) {
    selectItem(id - 100);
    return;
  }
  if (id == 70 || id == 71) {
    step(id == 70 ? -1 : 1);
    return;
  }
  if (id >= 60 && id <= 66) {
    tab = id - 60;
    auto list = filtered();
    if (list.empty()) {
      if(tab==6) status=L"Скопируйте папку сцены в Wallpapers рядом с FrostWall.exe";
      tab = 0;
      update();
      return;
    }
    selectItem(matches(library[selection].id, tab) ? selection : list.front());
    return;
  }
  if(id>=94&&id<=96){destination=id==96?0:id-93;status=assignments();update();return;}
  if(id==97){error_code ec;auto dir=home/L"Wallpapers";fs::create_directories(dir,ec);if(ec)error(L"Папка недоступна");else ShellExecuteW(form,L"open",dir.c_str(),nullptr,nullptr,SW_SHOW);return;}
  if (id == 80) {
    switchGame();
    return;
  }
  if (id == 81) {
    game.toggle();
    return;
  }
  if (id >= 82 && id <= 90) {
    chosen = id - 82;
    update();
    return;
  }
  if (id == 91 || id == 92) {
    if (id == 91)
      chooseApp(chosen);
    else
      apps[chosen].clear();
    appPaths(true);
    dirty = true;
    update();
    return;
  }
  if (id == 50 || id == 52 || id == 54 || id == 55) {
    if (drag >= 0)
      return;
    transition();
    page = id == 52 ? 0 : id == 50 ? (page ? 0 : 1) : id - 53;
    hover = 0;
    update();
    return;
  }
  if (id >= 20 && id < 26) {
    drag = id - 20;
#ifdef _WIN32
    SetCapture(form);
#endif
    adjust(x);
    return;
  }
  switch (id) {
  case 42:
    toggleSound(library[selection].id);
    return;
  case 40:
    cfg.pilot = !cfg.pilot;
    break;
  case 41:
    cfg.tracking = !cfg.tracking;
    break;
  case 30: {

#ifdef _WIN32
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

#else
    int item = chooseLogo();
#endif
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
  case 43:cfg.candyLook=!cfg.candyLook;break;
  case 44:cfg.antics=!cfg.antics;break;
  case 2:applyTarget();return;

#ifdef _WIN32
  case 3:
    play(selection, true);
    break;
  case 4:
    chooseFolder();
    break;
  case 5:
    ShellExecuteW(form, L"open", library[selection].dir.c_str(), 0, 0, SW_SHOW);
    break;

#else
  case 4:
    chooseFolder();
    return;
  case 5:
    openFolder();
    return;
#endif
  case 6:
    if (window)
      toggle();
    break;
  case 7:

#ifdef _WIN32
    if (registered)
      DestroyWindow(form);
    else
      error(L"Значок в трее недоступен. Оставьте окно открытым.");
    break;

#else
    gtk_window_iconify(GTK_WINDOW(form));
    return;
#endif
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
#ifdef _WIN32
    if (movie && movie->rate != (rate() > 30 ? 60 : 30)) {
      for (int i = 0; i < int(library.size()); ++i)
        if (scene && library[i].id == scene->info.id) {
          play(i, preview);
          break;
        }
    }
#endif
    break;
  case 11:
    if (!cfg.hardware)
      break;
#ifndef _WIN32
    cfg.cap = cfg.cap == 15 ? 24 : cfg.cap == 24 ? 30 : 15;
#else
    cfg.cap = cfg.cap == 60 ? 24 : cfg.cap == 24 ? 30 : 60;
#endif
#ifdef _WIN32
    if (movie && movie->rate != (rate() > 30 ? 60 : 30)) {
      for (int i = 0; i < int(library.size()); ++i)
        if (scene && library[i].id == scene->info.id) {
          play(i, preview);
          break;
        }
    }
#endif
    break;
  case 12:
    cfg.automatic = !cfg.automatic;
    break;

#ifdef _WIN32
  case 13:
    setRun();
    break;
  case 14:
    cfg.minimized = !cfg.minimized;
    break;
  case 53:
  case 16: {
    if (id == 53 && !cfg.hardware)
      return;
    auto &setting = id == 53 ? cfg.ultra : cfg.hardware;
    setting = !setting;
    if (window) {
      bool p = preview;
      releaseFrame();
      if (!play(p ? selection : current(), p)) {
        setting = !setting;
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
    msg << L"FrostWall 2.2 Winter x64\n"
        << (preview ? L"Предпросмотр"
            : DesktopHost::valid(shell, window)
                ? (shell.raised ? L"Рабочий стол · Progman / Layered"
                                : L"Рабочий стол · WorkerW")
                : L"Нет подключения к рабочему столу")
        << L"\n"
        << (gpu ? gpu->adapter : L"Обои не запущены")
        << (gpu ? L"  " + to_wstring(gpu->W) + L" × " + to_wstring(gpu->H)
                : L"")
        << L"\nРабочий набор: " << p.WorkingSetSize << L" байт\nPrivate Bytes: "
        << p.PrivateUsage << L" байт\nЧастота: " << fixed << setprecision(1)
        << fps << L" FPS\n"
        << root.wstring();
    MessageBoxW(form, msg.str().c_str(), L"Диагностика", MB_OK);
    break;
  }

#else
  case 53:
    cfg.ultra = !cfg.ultra;
    if (window)
      play(current());
    break;
#endif
  }
  dirty = true;
  save();
  update();
}
#ifdef _WIN32
LRESULT CALLBACK proc(HWND h, UINT u, WPARAM w, LPARAM l) {
  switch (u) {
  case WM_CREATE:
    SetTimer(h, 72, 16, nullptr);
    for (int i = 0; i < 4; i++)
      fonts[i] =
          CreateFont(-px(i == 3   ? 21
                         : i == 2 ? 26
                         : i == 1 ? 13
                                  : 15),
                     0, 0, 0, i >= 2 ? 700 : 500, FALSE, FALSE, FALSE,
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
  case WM_SIZE:
    if (w == SIZE_MINIMIZED) {
      if (gameOpen && game.mode == 1)
        game.toggle();
      releaseUI();
      KillTimer(h, 72);
    } else if (form) {
      SetTimer(h, 72, 16, nullptr);
      if (!gameOpen)
        refresh();
      else if (!bird.image)
        try {
          bird.load();
        } catch (...) {
          gameOpen = false;
          refresh();
        }
    }
    return 0;
  case WM_ACTIVATE:
    if (LOWORD(w) == WA_INACTIVE) {
      if (gameOpen && game.mode == 1)
        game.toggle();
      KillTimer(h, 72);
      SetTimer(h, 73, 1700, nullptr);
    } else {
      KillTimer(h, 73);
      SetTimer(h, 72, 16, nullptr);
      if (form && !gameOpen && !live.device && !live.factory)
        refresh();
    }
    return 0;
  case WM_TIMER:
    if (w == 71) {
      if (IsIconic(h) || now() - started >= .30)
        finish();
      update();
    }
    if (w == 72 && !IsIconic(h))
      tick();
    if (w == 73) {
      KillTimer(h, 73);
      if (!gameOpen && !IsIconic(h))
        refresh();
    }
    return 0;
  case WM_KEYUP:
  case WM_KEYDOWN:
    if (u == WM_KEYUP || !(l & (1LL << 30)))
      key(int(w), u == WM_KEYDOWN);
    return 0;
  case WM_MOUSEWHEEL:
    if (!gameOpen && drag < 0)
      step(short(HIWORD(w)) > 0 ? -1 : 1);
    return 0;
  case WM_MOUSELEAVE:
    hover = 0;
    update();
    return 0;
  case WM_MOUSEMOVE: {
    if (drag >= 0) {
      adjust(short(LOWORD(l)));
      return 0;
    }
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
    TrackMouseEvent(&track);
    moveMouse(short(LOWORD(l)), short(HIWORD(l)));
    if (hover)
      SetCursor(LoadCursor(nullptr, IDC_HAND));
    return 0;
  }
  case WM_LBUTTONUP:
    if (drag >= 0) {
      drag = -1;
      ReleaseCapture();
      save();
    }
    return 0;
  case WM_CAPTURECHANGED:
    if (drag >= 0)
      save();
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
    releaseUI();
    gameOpen = false;
    hits.clear();
    hover = page = tab = 0;
    drag = -1;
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
    UI::tab = 0;
    UI::cards.clear();
    UI::refresh();
    update();
  }
}
void openForm() {
  if (!form) {
    UI::scale = min(GetDpiForSystem() / 96.f,
                    (GetSystemMetrics(SM_CYSCREEN) - 100) / float(UI::height));
    UI::scale =
        min(UI::scale, (GetSystemMetrics(SM_CXSCREEN) - 36) / float(UI::width));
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

#else
}
#endif
