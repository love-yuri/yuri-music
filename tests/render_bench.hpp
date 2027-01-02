#pragma once

// 两个版本使用同一个离屏目标、窗口尺寸和静音 PCM。只统计已完成预热的帧。
inline void run_benchmark() {
  using namespace yuri;
  using namespace std::chrono;
  using Clock = steady_clock;
  auto ms = [](auto elapsed) {
    return duration<double, std::milli>(elapsed).count();
  };
  constexpr int width = 1080, height = 740, samples = 360;
  MainWindow main;
  ui::WindowBase &window = main;
  window.on_resize(width, height);
  auto &device = graphics::rhi::default_device();
  auto target = device.create_offscreen_target(width, height, 3);
  std::ofstream out("frames.csv");
  std::ofstream info("device.txt");
  info << device.adapter_name() << "\n";
  out << "scene,index,cpu_ms,wall_ms,gpu_ms\n";
  auto frame = [&](bool timed) {
    auto t0 = Clock::now();
    auto *canvas = target->begin_frame();
    auto t1 = Clock::now();
    ui::dispatcher.process_pending();
    ui::advance(window);
    window.content().update_layout();
    window.arrange_overlays();
    canvas->clear(ui::theme::theme().colors.page);
    canvas->save();
    window.content().render(canvas);
    for (auto *item : window.overlays()) {
      if (item->visible()) item->render(canvas);
    }
    canvas->restore();
    target->submit(timed);
    const auto t2 = Clock::now();
    return std::array<double, 3> {
      ms(t2 - t1), ms(t2 - t0), static_cast<double>(target->take_gpu_frame_ms())
    };
  };

  auto measure = [&](std::string_view scene) {
    const auto begin = Clock::now();
    do {
      frame(false);
      std::this_thread::sleep_for(milliseconds(12));
    } while (Clock::now() - begin < milliseconds(920));
    target->wait_idle();
    if (!ui::save_capture(window, std::string(scene) + ".png", ui::theme::theme().colors.page, 1.f))
      throw std::runtime_error("capture failed");
    for (int i = 0; i < 30; ++i) frame(true);
    std::array<std::array<double, 3>, samples> measurements;
    const auto start = Clock::now();
    for (auto &entry : measurements) entry = frame(true);
    target->wait_idle();
    info << scene << " wall ms/frame " << ms(Clock::now() - start) / samples << std::endl;
    for (int i = 0; i < samples; ++i) {
      const auto &a = measurements[i];
      out << scene << ',' << i << ',' << a[0] << ',' << a[1] << ',' << a[2] << '\n';
    }
    out.flush();
  };

  measure("home");
  write_silence();
  auto &audio = player::bass24_player();
  SongInfo sample {
    .title = "日落之前", .artist = "沿岸乐队", .album_name = "穿过群山", .duration = 30
  };
  audio.play_song(sample, std::filesystem::absolute("silence.wav"), player::AudioQuality::standard);
  measure("playing");
  if (audio.state() != player::PlaybackState::playing)
    throw std::runtime_error("BASS could not open silent PCM");
  window.on_pointer_motion(45.f, 695.f);
  window.on_pointer_button(ui::MouseButton::Left, true, 45.f, 695.f);
  window.on_pointer_button(ui::MouseButton::Left, false, 45.f, 695.f);
  window.on_pointer_leave();
  measure("detail");
  audio.stop();
}
