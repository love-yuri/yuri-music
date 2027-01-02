#pragma once

// 只读附加已有账号，在空工作目录创建测试实例，统计真实界面和图片的开销。
// 不输出账号、歌名和图片，不请求网络音频或歌词。默认只运行离线路径。
void attach_profile(std::string path) {
  if (!std::filesystem::is_regular_file(path) || path.find_first_of("?#%") != std::string::npos)
    throw std::runtime_error("profile path");
  std::cerr.setstate(std::ios::failbit);
  std::cout.setstate(std::ios::failbit);
  auto &db = *sqlite::instance();
  const auto uri =
    "file:/" + std::filesystem::absolute(path).generic_string() + "?mode=ro&immutable=1";
  db.execute("ATTACH DATABASE ? AS original", { uri });
  // 模拟刚刚续期，避免只读测试轮换真实账号的凭据。
  db.execute(
    "CREATE TEMP VIEW user AS SELECT rowid AS rowid, qq, cookie, nick_name, avatar_url, "
    "expires_at, unixepoch() AS refreshed_at FROM original.user"
  );
  db.execute("CREATE TEMP TRIGGER ignore_update INSTEAD OF UPDATE ON user BEGIN SELECT 1; END;");
}

void check_memory(const char *path, bool stress) {
  using namespace std::chrono;
  std::ofstream out("usage.csv");
  out << "stage,working_mib,private_mib,peak_working_mib,items" << std::endl;
  auto &state = music::library();
  auto sample = [&](std::string_view stage) {
    std::uint64_t ws = 0, priv = 0, peak = 0;
    memory_bytes(ws, priv, peak);
    out << stage << ',' << ws / 1048576. << ',' << priv / 1048576. << ',' << peak / 1048576. << ','
        << state.tracks.get().size() << std::endl;
  };
  sample("start");
  if (path) attach_profile(path);
  {
    MainWindow window;
    window.on_resize(1080, 740);
    if (path) {
      auto &profile = *store::user_profile_store;
      check(
        wait_for(
          [&] {
            return profile.logged_in.get();
          },
          12
        ),
        "verified profile"
      );
      if (!profile.logged_in.get()) return;
    }
    sample("window");
    auto target = graphics::rhi::default_device().create_offscreen_target(1350, 925, 3);
    auto frame = [&](double dt = 16.67) {
      ui::dispatcher.process_pending();
      ui::seek_animations(window, dt);
      window.content().update_layout();
      window.arrange_overlays();
      auto *c = target->begin_frame();
      c->clear(ui::theme::theme().colors.page);
      c->save();
      c->scale(1.25f, 1.25f);
      window.content().render(c);
      for (auto *overlay : window.overlays())
        if (overlay->visible()) overlay->render(c);
      c->restore();
      target->submit(false);
    };
    auto stage = [&](std::string_view label, int duration = 0) {
      for (int i = 0; i < 26; ++i) frame();
      const auto until = steady_clock::now() + milliseconds(duration);
      while ((state.busy.get() || steady_clock::now() < until)
             && steady_clock::now() < until + seconds(8)) {
        frame();
        std::this_thread::sleep_for(milliseconds(15));
      }
      for (int i = 0; i < 8; ++i) frame(120.);
      target->wait_idle();
      sample(label);
    };
    stage("home", 350);
    std::vector<double> theme_cost;
    for (int i = 1; i <= 20; ++i) {
      const auto begin = steady_clock::now();
      state.dark = !state.dark.get();
      theme_cost.push_back(duration<double, std::milli>(steady_clock::now() - begin).count());
      for (int j = 0; j < 45; ++j) frame();
      if (i == 1 || i == 5 || i == 20) stage("theme-" + std::to_string(i));
    }
    std::ranges::sort(theme_cost);
    report << "theme setup ms median " << (theme_cost[9] + theme_cost[10]) * .5 << ", p95 "
           << theme_cost[18] << std::endl;
    for (int i = 0; i < 7; ++i) {
      state.visit("recent");
      stage("recent");
      state.visit("home");
      stage("return-home");
    }
    // 悬停长横幅时阴影的半径、偏移和透明度在数帧内变化。
    for (int i = 1; i <= 3; ++i) {
      window.on_pointer_motion(610, 235);
      stage("hover-" + std::to_string(i));
      window.on_pointer_leave();
      stage("leave-" + std::to_string(i));
    }
    if (path) {
      for (auto page : { "daily", "mix", "albums", "radio", "favorites" }) {
        state.visit(page);
        stage(page, 1500);
        check(!state.login_needed.get() && state.notice.get().empty(), page);
      }
      for (int j = 0; j < 16; ++j) {
        window.on_pointer_axis(610, 240, 0, -4.f);
        frame();
        for (int i = 0; i < 12; ++i) frame();
        stage("scroll-" + std::to_string(j + 1), 200);
      }
      stage("loaded", 1200);
      state.visit("home");
      stage("after-covers", 500);
    }
    window.on_pointer_motion(610, 235);
    stage("before-play");
    write_silence();
    auto &audio = player::bass24_player();
    SongInfo track { .title = "秋天的海", .artist = "沿岸", .album_name = "山川", .duration = 30 };
    audio.play_song(
      track, std::filesystem::absolute("silence.wav"), player::AudioQuality::standard
    );
    stage("playing", 700);
    for (int i = 0; i < (stress ? 40 : 5); ++i) {
      window.toggle_song_detail();
      stage("open-detail");
      window.toggle_song_detail();
      stage("close-detail");
      if (stress) {
        std::uint64_t ws, priv, peak;
        memory_bytes(ws, priv, peak);
        if (priv > 300u * 1024 * 1024) {
          check(false, "unbounded detail transition memory");
          break;
        }
      }
    }
    audio.stop();
    stage("stopped", 900);
  }
  sample("destroyed");
}
