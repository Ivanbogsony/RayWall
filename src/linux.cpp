#include "render.h"
#include "audio.h"
#include <glib-unix.h>
GtkWidget *form = nullptr, *window = nullptr;
vector<Manifest> library;
int selection = 0;
double fps = 0, sceneTime = 0;
bool paused = false, covered = false, gameOpen = false, dirty = false,
     hidden = false;
wstring status = L"Выберите обои из коллекции";
const wchar_t *qualityText[] = {L"Экономичный", L"Баланс", L"Плавный"};
const wchar_t *activityText[] = {L"Спокойный", L"Обычный", L"Игривый"};
bool stopped() { return paused || gameOpen || (cfg.automatic && covered); }
bool musical(const string &id) { return id == "alienbeat" || movieFrames(id); }
bool &soundOf(const string &id) {
  return movieFrames(id) ? cfg.movieSound : cfg.beatSound;
}
void update() {
  if (form && !hidden)
    gtk_widget_queue_draw(form);
}
void logText(wstring s) { cerr << utf(s) << endl; }
void error(wstring s) {
  logText(s);
  status = s;
  update();
}
void save() { ofstream(root / "settings.json") << J(cfg).dump(2); }
int current() {
  for (int i = 0; i < int(library.size()); ++i)
    if (library[i].id == cfg.id)
      return i;
  return 0;
}
void toggle() { paused = !paused; }
void toggleSound(const string &id) {
  auto &a = soundOf(id);
  a = !a;
  save();
  update();
}
void play(int);
void disableWallpaper();
void chooseFolder();
void openFolder() {
  auto link =
      g_filename_to_uri(library[selection].dir.c_str(), nullptr, nullptr);
  if (link) {
    gtk_show_uri_on_window(GTK_WINDOW(form), link, GDK_CURRENT_TIME, nullptr);
    g_free(link);
  }
}
string choose(bool folder) {
  auto d = gtk_file_chooser_dialog_new(
      folder ? "Папка обоев" : "Исполняемый файл", GTK_WINDOW(form),
      folder ? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER
             : GTK_FILE_CHOOSER_ACTION_OPEN,
      "Отмена", GTK_RESPONSE_CANCEL, "Выбрать", GTK_RESPONSE_ACCEPT, nullptr);
  string path;
  if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
    auto s = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    if (s)
      path = s;
    g_free(s);
  }
  gtk_widget_destroy(d);
  return path;
}
void chooseApp(int i) {
  auto path = choose(false);
  if (path.empty())
    return;
  if (fs::is_regular_file(path) && !access(path.c_str(), X_OK))
    apps[i] = path;
  else
    error(L"Нужен исполняемый файл");
}
int chooseLogo() {
  auto d =
      gtk_dialog_new_with_buttons("Плашки", GTK_WINDOW(form), GTK_DIALOG_MODAL,
                                  "Готово", GTK_RESPONSE_ACCEPT, nullptr);
  int mask = 0;
  vector<HWND> checks;
  for (int i = 0; i < 10; i++) {
    auto c = gtk_check_button_new_with_label(i == 9 ? "Бог Сони AI"
                                                    : utf(namesAI[i]).c_str());
    checks.push_back(c);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(c), cfg.models & (1 << i));
    gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(d))),
                      c);
  }
  gtk_widget_show_all(d);
  if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
    for (int i = 0; i < 10; i++)
      if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(checks[i])))
        mask |= 1 << i;
    if (mask)
      cfg.models = mask;
  }
  gtk_widget_destroy(d);
  return 0;
}
#include "ui.h"
unique_ptr<Scene> scene;
unique_ptr<GPU> device;
UI::MiniPlayer film;
#include "stream.h"
double nextFrame = 0, last = 0;
pid_t audioPid = 0;
void endAudio() {
  if (audioPid > 0) {
    kill(audioPid, SIGKILL);
    waitpid(audioPid, nullptr, 0);
    audioPid = 0;
  }
}
void audio() {
  auto &m = scene->info;
  if (!musical(m.id) || !soundOf(m.id)) {
    endAudio();
    return;
  }
  if (audioPid && waitpid(audioPid, nullptr, WNOHANG) == 0)
    return;
  audioPid = 0;
  auto path = m.dir / "assets/beat.pcm";
  if (access(path.c_str(), R_OK))
    return;
  double duration = (movieFrames(m.id) ? movieFrames(m.id) : 412) / 60.;
  string start = to_string(fmod(sceneTime, duration));
  const char *args[] = {"ffplay",      "-loglevel",  "error", "-nodisp",
                        "-autoexit",   "-f",         "s16le", "-ar",
                        "48000",       "-ac",        "2",     "-ss",
                        start.c_str(), path.c_str(), nullptr};
  if (posix_spawnp(&audioPid, "ffplay", nullptr, nullptr, (char *const *)args,
                   environ)) {
    audioPid = 0;
    soundOf(m.id) = false;
    error(L"Для звука нужен ffplay");
  }
}
void chooseFolder() {
  auto path = choose(true);
  if (path.empty())
    return;
  try {
    Scene temp(path, nullptr);
    for (auto &m : library)
      check(m.id != temp.info.id, "Этот ID уже занят");
    check(library.size() < 128 && !isSpecial(temp.info.id) &&
              !movieFrames(temp.info.id),
          "Неподдерживаемая сцена");
    library.push_back(temp.info);
    ofstream(root / "imports", ios::app) << quoted(path) << '\n';
    UI::tab = 0;
    UI::selectItem(library.size() - 1);
  } catch (exception &e) {
    error(wide(e.what()));
  }
}
void disableWallpaper() {
  cinema.close();
  cinema.failed = false;
  bars.close();
  endAudio();
  scene.reset();
  device.reset();
  film = UI::MiniPlayer{};
  if (window) {
    gtk_widget_destroy(window);
    window = nullptr;
  }
  cfg.applied = false;
  status = L"Обои выключены";
  covered = false;
}
bool x11() { return GDK_IS_X11_DISPLAY(gdk_display_get_default()); }
bool appActive() {
  if (!x11())
    return false;
  auto ds = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
  auto prop = [&](Window w, const char *key) {
    Atom ty;
    int format;
    unsigned long n, after, v = 0;
    unsigned char *p = nullptr;
    if (!XGetWindowProperty(ds, w, XInternAtom(ds, key, False), 0, 1, False,
                            AnyPropertyType, &ty, &format, &n, &after, &p) &&
        n && p && format == 32)
      v = *(unsigned long *)p;
    if (p)
      XFree(p);
    return v;
  };
  auto w = prop(DefaultRootWindow(ds), "_NET_ACTIVE_WINDOW");
  if (!w || w == GDK_WINDOW_XID(gtk_widget_get_window(form)))
    return false;
  gdk_x11_display_error_trap_push(gdk_display_get_default());
  auto type = prop(w, "_NET_WM_WINDOW_TYPE");
  gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default());
  return type != XInternAtom(ds, "_NET_WM_WINDOW_TYPE_DESKTOP", False) &&
         type != XInternAtom(ds, "_NET_WM_WINDOW_TYPE_DOCK", False);
}
void setShape(GtkWidget *w, GtkAllocation *a, gpointer) {
  if (!gtk_widget_get_realized(w))
    return;
  auto r = cairo_region_create();
  if (scene && scene->info.id == "launch") {
    double z = min(a->width / 1920., a->height / 1080.);
    for (int i = 0; i < 9; i++) {
      cairo_rectangle_int_t rect{
          int(a->width * .5 + ((i % 3 - 1) * 252 - 80) * z),
          int(a->height * .5 + ((i / 3 - 1) * 238 - 80) * z), int(160 * z),
          int(160 * z)};
      cairo_region_union_rectangle(r, &rect);
    }
  }
  gtk_widget_input_shape_combine_region(w, r);
  cairo_region_destroy(r);
}
gboolean wallpaperClick(GtkWidget *w, GdkEventButton *ev, gpointer) {
  if (!scene || scene->info.id != "launch" || ev->type != GDK_2BUTTON_PRESS ||
      ev->button != 1)
    return FALSE;
  int i = iconAt(ev->x, ev->y, gtk_widget_get_allocated_width(w),
                 gtk_widget_get_allocated_height(w));
  if (i < 0)
    return FALSE;
  if (apps[i].empty() || !P(apps[i]).is_absolute() ||
      access(apps[i].c_str(), X_OK)) {
    gtk_window_present(GTK_WINDOW(form));
    error(L"Назначьте приложение в настройках AI Dock.");
    return TRUE;
  }
  char *argv[] = {apps[i].data(), nullptr};
  if (!g_spawn_async(nullptr, argv, nullptr, G_SPAWN_DEFAULT, nullptr, nullptr,
                     nullptr, nullptr))
    error(L"Не удалось открыть приложение");
  return TRUE;
}
gboolean wallDraw(GtkWidget *w, cairo_t *cr, gpointer) {
  if (!scene)
    return FALSE;
  auto W = gtk_widget_get_allocated_width(w),
       H = gtk_widget_get_allocated_height(w);
  if (!film.rgb.empty()) {
    bool full = !cinema.frame.empty();
    double scale = max(W / 16., H / 9.);
    int w = int(scale * 16), h = int(scale * 9);
    UI::raster(cr, {(W - w) / 2, (H - h) / 2, (W - w) / 2 + w, (H - h) / 2 + h},
               full ? (void *)cinema.frame.data() : film.rgb.data(),
               full ? cinema.w : 512, full ? cinema.h : 288);
  } else if (device)
    UI::raster(cr, {0, 0, W, H}, device->cpu->screen.data(), device->W,
               device->H);
  return TRUE;
}
void play(int index) {
  if (!x11()) {
    error(L"Живые обои требуют сеанса X11. Галерея и игра доступны.");
    return;
  }
  disableWallpaper();
  try {
    auto display = gdk_display_get_default();
    auto monitor = gdk_display_get_primary_monitor(display);
    if (!monitor)
      monitor = gdk_display_get_monitor(display, 0);
    GdkRectangle area;
    gdk_monitor_get_geometry(monitor, &area);
    window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    auto win = GTK_WINDOW(window);
    gtk_window_set_title(win, "FrostWall Desktop");
    gtk_window_set_type_hint(win, GDK_WINDOW_TYPE_HINT_DESKTOP);
    gtk_window_set_decorated(win, FALSE);
    gtk_window_set_keep_below(win, TRUE);
    gtk_window_set_skip_taskbar_hint(win, TRUE);
    gtk_window_set_skip_pager_hint(win, TRUE);
    gtk_window_set_accept_focus(win, FALSE);
    gtk_window_stick(win);
    gtk_window_move(win, area.x, area.y);
    gtk_window_set_default_size(win, area.width, area.height);
    auto &m = library[index];
    if (movieFrames(m.id)) {
      film.openMovie(m);
      film.decode();
      scene = make_unique<Scene>(m.dir, nullptr);
    } else {
      double factor = cfg.ultra
                          ? min(3840. / area.width, 2160. / area.height)
                          : min({1., 960. / area.width, 540. / area.height});
      device = make_unique<GPU>(window, max(1, int(area.width * factor)),
                                max(1, int(area.height * factor)));
      scene = make_unique<Scene>(m.dir, device.get());
    }
    gtk_widget_add_events(window, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(window, "draw", G_CALLBACK(wallDraw), nullptr);
    g_signal_connect(window, "size-allocate", G_CALLBACK(setShape), nullptr);
    g_signal_connect(window, "button-press-event", G_CALLBACK(wallpaperClick),
                     nullptr);
    g_signal_connect(window, "delete-event", G_CALLBACK(gtk_true), nullptr);
    gtk_widget_show_all(window);
    gdk_window_lower(gtk_widget_get_window(window));
    GtkAllocation allocation;
    gtk_widget_get_allocation(window, &allocation);
    setShape(window, &allocation, nullptr);
    cfg.id = m.id;
    cfg.applied = true;
    last = now();
    nextFrame = sceneTime = 0;
    covered = false;
    dirty = true;
    status = L"На рабочем столе  ·  " + wide(m.title);
    save();
  } catch (exception &e) {
    disableWallpaper();
    error(wide(e.what()));
  }
}
bool inactive = false;
gboolean timer(gpointer) {
  static double checkTime = 0, stamp = 0, freeze = 0;
  static int frames = 0;
  double t = now();
  if (t > checkTime) {
    checkTime = t + .16;
    covered = window && cfg.automatic && appActive();
  }
  if (!hidden && !inactive)
    UI::tick();
  if (!scene)
    return TRUE;
  if (stopped()) {
    last = t;
    bars.close();
    endAudio();
    cinema.close();
    if (!freeze)
      freeze = t;
    if (t - freeze > 6 && device && !scene->textures.empty() &&
        !scene->textures.begin()->second.pixels.empty()) {
      for (auto &[key, tex] : scene->textures)
        vector<UINT>().swap(tex.pixels);
      dirty = true;
    }
    return TRUE;
  }
  freeze = 0;
  if (t < nextFrame && !dirty)
    return TRUE;
  try {

    if (device && dirty && !scene->textures.empty() &&
        scene->textures.begin()->second.pixels.empty()) {
      auto path = scene->info.dir;
      scene = make_unique<Scene>(path, device.get());
    }
    auto &name = scene->info.id;
    double speed = name == "planet"                    ? cfg.orbit[5] * .01
                   : (musical(name) || name == "vibe") ? 1.
                                                       : cfg.motion * .01;
    sceneTime += clamp(t - last, 0., .12) * speed;
    last = t;
    audio();
    if (name == "cava")
      bars.tick();
    if (device) {
      Painter p{*device, *scene, sceneTime};
      p.frame();
    } else {
      if (cfg.ultra || cfg.quality == 2)
        cinema.start(scene->info, sceneTime);
      else if (cinema.child)
        cinema.close();
      if (cinema.frame.empty()) {
        film.time = sceneTime;
        film.decode();
      }
    }
    frames++;
    if (t - stamp >= 1) {
      fps = frames / (t - stamp);
      frames = 0;
      stamp = t;
    }
    gtk_widget_queue_draw(window);
    nextFrame = t + 1. / min(cfg.cap, array<int, 3>{15, 24, 30}[cfg.quality]);
    dirty = false;
  } catch (exception &e) {
    disableWallpaper();
    error(wide(e.what()));
  }
  return TRUE;
}
gboolean keyEvent(GtkWidget *, GdkEventKey *e, gpointer) {
  int key = e->keyval == GDK_KEY_Left     ? 37
            : e->keyval == GDK_KEY_Right  ? 39
            : e->keyval == GDK_KEY_Escape ? 27
            : e->keyval == GDK_KEY_space  ? 32
                                          : 0;
  if (key)
    UI::key(key, e->type == GDK_KEY_PRESS);
  return key != 0;
}
gboolean mouseEvent(GtkWidget *, GdkEventButton *e, gpointer) {
  if (e->button != 1)
    return FALSE;
  if (e->type == GDK_BUTTON_PRESS)
    UI::clicked(int(e->x), int(e->y));
  if (e->type == GDK_BUTTON_RELEASE && UI::drag >= 0) {
    UI::drag = -1;
    save();
  }
  return TRUE;
}
gboolean motionEvent(GtkWidget *, GdkEventMotion *e, gpointer) {
  if (UI::drag >= 0)
    UI::adjust(int(e->x));
  else
    UI::moveMouse(int(e->x), int(e->y));
  return TRUE;
}
gboolean wheel(GtkWidget *, GdkEventScroll *e, gpointer) {
  if (!gameOpen && UI::drag < 0)
    UI::step(e->direction == GDK_SCROLL_UP ? -1 : 1);
  return TRUE;
}
gboolean focusEvent(GtkWidget *, GdkEventFocus *e, gpointer) {
  inactive = !e->in;
  if (inactive) {
    if (gameOpen && UI::game.mode == 1)
      UI::game.toggle();
    if (!gameOpen)
      UI::refresh();
  } else if (!gameOpen)
    UI::refresh();
  update();
  return FALSE;
}
gboolean visibility(GtkWidget *, GdkEventWindowState *e, gpointer) {
  hidden = e->new_window_state & GDK_WINDOW_STATE_ICONIFIED;
  if (hidden && !gameOpen)
    UI::releaseUI();
  else if (!hidden && !gameOpen && UI::thumb.empty() && !UI::live.pixels())
    UI::refresh();
  return FALSE;
}
gboolean drawMenu(GtkWidget *, cairo_t *c, gpointer) {
  UI::paint(c);
  return TRUE;
}
void scan() {
  for (auto &d : fs::directory_iterator(home / "scenes"))
    try {
      auto m = manifest(d.path());
      if (d.path().filename() == m.id)
        library.push_back(m);
    } catch (...) {
    }
  sort(library.begin(), library.end(),
       [](auto &a, auto &b) { return a.id < b.id; });
  ifstream f(root / "imports");
  string p;
  while (library.size() < 128 && f >> quoted(p))
    try {
      auto m = manifest(p);
      if (!isSpecial(m.id) && !movieFrames(m.id) &&
          none_of(library.begin(), library.end(),
                  [&](auto &a) { return a.id == m.id; }))
        library.push_back(m);
    } catch (...) {
    }
  check(!library.empty(), "Нет обоев");
  selection = current();
}
void demo() {
  using namespace UI;
  auto canvas = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height);
  auto dc = cairo_create(canvas);
  auto shot = [&](string file) {
    started = 0;
    paint(dc);
    cairo_surface_write_to_png(canvas, (file + ".png").c_str());
  };
  for (int i = 0; i < int(library.size()); ++i) {
    selection = i;
    refresh();
    live.due = 0;
    live.tick(now());
    check(live.pixels(), "No preview " + library[i].id);
    live.due = 0;
    live.tick(now() + .08);
    shot(library[i].id);
    page = 1;
    shot(library[i].id + "-options");
    page = 0;
    cerr << library[i].id << " ok\n";
  }
  switchGame();
  check(gameOpen, "Sprite");
  shot("game");
  game.toggle();
  for (int i = 0; i < 320; i++)
    game.step(.008);
  shot("playing");
  game.drops = {{game.player, 525, 100, 0}};
  game.step(.008);
  check(game.score >= 10, "Score");
  game.drops = {{game.player, 525, 100, 2}};
  game.step(.008);
  check(game.shield > 4, "Shield");
  game.shield = game.hit = 0;
  game.lives = 1;
  game.drops = {{game.player, 525, 100, 1}};
  game.step(.008);
  check(game.mode == 3, "Lives");
  game.toggle();
  check(game.lives == 3 && game.score == 0, "Restart");
  switchGame();
  check(iconAt(960, 540, 1920, 1080) == 4 && iconAt(0, 0, 1920, 1080) == -1,
        "Dock");
  releaseUI();
  cairo_destroy(dc);
  cairo_surface_destroy(canvas);
}
int main(int argc, char **argv) {
  try {
    home = fs::canonical("/proc/self/exe").parent_path();
    bool test = argc > 1 && string(argv[1]) == "--render-test";
    root = (test || (argc > 1 && string(argv[1]).ends_with("-test")))
               ? fs::current_path() / "test-data"
               : P(g_get_user_config_dir()) / "frostwall";
    fs::create_directories(root);
    if (!test)
      try {
        auto c = readJ(root / "settings.json", 32768).get<Settings>();
        if (c.quality >= 0 && c.quality <= 2 && c.activity >= 0 &&
            c.activity <= 2 && c.cap >= 15 && c.cap <= 60 && c.models > 0 &&
            (c.models & 1023))
          cfg = c;
      } catch (...) {
      }
    cfg.hardware = true;
    appPaths(false);
    scan();
    if (test) {
      demo();
      return 0;
    }
    if (argc > 1 && string(argv[1]) == "--spectrum-test") {
      for (int i = 0; i < 80; i++) {
        bars.tick();
        if (spectrum[47] > .99f)
          break;
        usleep(12500);
      }
      check(spectrum[0] == 0 && spectrum[47] > .99f && spectrum[24] > .49f,
            "Unexpected spectrum");
      bars.close();
      cerr << "48 spectrum bins ok" << endl;
      return 0;
    }
    if (argc > 1 && string(argv[1]) == "--video-test") {
      for (auto &m : library)
        if (movieFrames(m.id)) {
          cinema.start(m, 1.0);
          double start = now();
          while (cinema.frame.empty() && now() - start < 5) {
            g_main_context_iteration(nullptr, FALSE);
            usleep(300);
          }
          check(cinema.frame.size() == size_t(cinema.w * cinema.h * 4),
                "Video " + m.id);
          cinema.close();
          cerr << m.id << " full frame ok" << endl;
        }
      return 0;
    }
    gtk_init(&argc, &argv);
    form = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    auto display = gdk_display_get_default();
    auto monitor = gdk_display_get_primary_monitor(display);
    if (!monitor)
      monitor = gdk_display_get_monitor(display, 0);
    GdkRectangle area;
    gdk_monitor_get_workarea(monitor, &area);
    UI::scale =
        min({1.5f, (area.width - 28) / 1120.f, (area.height - 70) / 756.f});
    gtk_window_set_title(GTK_WINDOW(form), "FrostWall 2.1  ·  Winter");
    gtk_window_set_resizable(GTK_WINDOW(form), FALSE);
    gtk_widget_set_size_request(form, UI::px(UI::width), UI::px(UI::height));
    gtk_widget_add_events(form, GDK_BUTTON_PRESS_MASK |
                                    GDK_BUTTON_RELEASE_MASK |
                                    GDK_POINTER_MOTION_MASK | GDK_SCROLL_MASK |
                                    GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK |
                                    GDK_FOCUS_CHANGE_MASK);
    g_signal_connect(form, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
    g_signal_connect(form, "draw", G_CALLBACK(drawMenu), nullptr);
    g_signal_connect(form, "key-press-event", G_CALLBACK(keyEvent), nullptr);
    g_signal_connect(form, "key-release-event", G_CALLBACK(keyEvent), nullptr);
    g_signal_connect(form, "button-press-event", G_CALLBACK(mouseEvent),
                     nullptr);
    g_signal_connect(form, "button-release-event", G_CALLBACK(mouseEvent),
                     nullptr);
    g_signal_connect(form, "motion-notify-event", G_CALLBACK(motionEvent),
                     nullptr);
    g_signal_connect(form, "scroll-event", G_CALLBACK(wheel), nullptr);
    g_signal_connect(form, "focus-out-event", G_CALLBACK(focusEvent), nullptr);
    g_signal_connect(form, "focus-in-event", G_CALLBACK(focusEvent), nullptr);
    g_signal_connect(form, "window-state-event", G_CALLBACK(visibility),
                     nullptr);
    UI::refresh();
    gtk_widget_show_all(form);
    if (cfg.applied)
      play(current());
    g_timeout_add(16, timer, nullptr);
    gtk_main();
    save();
    UI::releaseUI();
    disableWallpaper();
  } catch (exception &e) {
    cerr << e.what() << endl;
    return 1;
  }
}
