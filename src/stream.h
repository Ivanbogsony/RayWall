#pragma once
// Only used for high-quality video on X11. Nonblocking, one frame in flight.
// Eco mode and the gallery never start an external decoder.
struct Stream {
  int fd = -1, w = 0, h = 0;
  pid_t child = 0;
  vector<BYTE> incoming, frame;
  size_t used = 0;
  bool failed = false;
  guint watch = 0;
  void close() {
    if (watch) {
      g_source_remove(watch);
      watch = 0;
    }
    if (child > 0) {
      kill(child, SIGKILL);
      waitpid(child, nullptr, 0);
      child = 0;
    }
    if (fd >= 0) {
      ::close(fd);
      fd = -1;
    }
    used = 0;
    vector<BYTE>().swap(incoming);
    vector<BYTE>().swap(frame);
  }
  ~Stream() { close(); }
  static gboolean readFrame(gint fd, GIOCondition condition, gpointer data) {
    auto &v = *(Stream *)data;
    for (int n = 0; n < 128; n++) {
      auto len =
          ::read(fd, v.incoming.data() + v.used, v.incoming.size() - v.used);
      if (len < 0 && errno == EAGAIN)
        return G_SOURCE_CONTINUE;
      if (len <= 0) {
        v.failed = true;
        v.watch = 0;
        v.close();
        return G_SOURCE_REMOVE;
      }
      v.used += len;
      if (v.used == v.incoming.size()) {
        swap(v.frame, v.incoming);
        v.incoming.resize(v.frame.size());
        v.used = 0;
        if (window)
          gtk_widget_queue_draw(window);
        return G_SOURCE_CONTINUE;
      }
    }
    return G_SOURCE_CONTINUE;
  }
  void start(const Manifest &m, double t) {
    if (failed || child)
      return;
    w = m.id == "ascension" ? 1920 : 1280;
    h = w * 9 / 16;
    string start = to_string(fmod(t, movieFrames(m.id) / 60.));
    P path = m.dir / "assets/eco.mp4";
    if (!fs::is_regular_file(path)) {
      failed = true;
      return;
    }
    const char *args[] = {"ffmpeg",     "-nostdin", "-loglevel",
                          "error",      "-re",      "-stream_loop",
                          "-1",         "-ss",      start.c_str(),
                          "-threads",   "2",        "-i",
                          path.c_str(), "-an",      "-filter_threads",
                          "1",          "-vf",      "fps=24",
                          "-pix_fmt",   "bgra",     "-f",
                          "rawvideo",   "pipe:1",   nullptr};
    int p[2];
    if (pipe2(p, O_CLOEXEC)) {
      failed = true;
      return;
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, p[1], 1);
    int result = posix_spawnp(&child, "ffmpeg", &actions, nullptr,
                              (char *const *)args, environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(p[1]);
    fd = p[0];
    fcntl(fd, F_SETFL, O_NONBLOCK);
    if (result) {
      child = 0;
      failed = true;
      close();
      return;
    }
    incoming.resize(w * h * 4);
    watch = g_unix_fd_add(fd, GIOCondition(G_IO_IN | G_IO_HUP | G_IO_ERR),
                          readFrame, this);
  }
} cinema;
