export module music.metrics;

import std;
import yuri.ui;
import yuri.graphics;
import yuri.core;

using namespace yuri;

export namespace music {

struct Summary {
  std::string loop;
  std::string total;
  std::string cpu;
  std::string gpu;
  std::string heading;
  bool operator==(const Summary &) const = default;
};

struct WindowSample {
  std::string id;
  std::string title;
  std::string resolution;
  std::string draw;
  std::string fps;
  std::string duration;
  std::string stages;
  std::string cpu;
  std::string gpu;
  std::string footer;
  double cpu_rate = 0;
  double gpu_rate = -1;
  double frame_ms = -1;
  bool operator==(const WindowSample &) const = default;
};

/** 曲线按窗口 ID 单独绑定，列表只持有可见的格式化读数。 */
class MonitorModel {
public:
  ui::Property<Summary> summary;
  ui::Property<std::vector<WindowSample>> samples;
  std::unordered_map<std::string, ui::Property<std::vector<float>>> series;

  void update(profiling::RenderSnapshot snapshot);

  void clear() {
    samples.set({});
    series.clear();
    summary.set({});
  }
};

MonitorModel &monitor_model() {
  return *injector->get_required_service<MonitorModel>();
}

const ui::Property<Summary> &summary() {
  return monitor_model().summary;
}

const ui::Property<std::vector<WindowSample>> &windows() {
  return monitor_model().samples;
}

} // namespace music

namespace music {

std::string percent(double value) {
  return std::format("{:.0f}%", value);
}

WindowSample make_sample(const profiling::WindowStats &s) {
  WindowSample row;
  row.id = std::to_string(s.id);
  row.title = s.title.empty() ? "未命名窗口" : s.title;
  row.resolution = std::format("{}{} × {}", s.visible ? "" : "已隐藏 · ", s.width, s.height);
  row.draw = std::format(
    "{} 次绘制 · {} 层 · {} KiB",
    s.counters.draw_calls,
    s.counters.layer_count,
    s.counters.upload_bytes / 1024
  );
  row.fps = !s.active ? "空闲" : s.fps > 0 ? std::format("{:.1f} FPS", s.fps) : "-- FPS";
  row.duration = s.active && s.frame_ms > 0 ?
                   std::format("平均 {:.2f} ms · 峰值 {:.2f} ms", s.frame_ms, s.max_frame_ms) :
                   "-- ms";
  row.stages =
    s.active ?
      std::format(
        "取帧 {:.2f}  布局 {:.2f}  绘制 {:.2f}  录制 {:.2f}  呈现 {:.2f} ms",
        s.acquire_ms,
        s.layout_ms,
        s.render_ms,
        s.record_ms,
        s.present_ms
      ) :
      "最近 1 秒无新帧";
  row.frame_ms = s.active ? s.frame_ms : -1;
  row.cpu_rate = s.cpu_percent;
  row.cpu = percent(s.cpu_percent);
  if (s.gpu_percent >= 0 && s.gpu_ms >= 0) {
    row.gpu_rate = s.gpu_percent;
    row.gpu = std::format("{:.0f}% · {:.2f} ms", s.gpu_percent, s.gpu_ms);
  } else {
    row.gpu = "不可用";
  }
  row.footer = std::format(
    "空闲 {}/{} 帧（{:.0f}%） · 累计 {} 帧",
    s.idle_frame_count,
    s.sampled_frames,
    s.idle_ratio * 100.,
    s.frame_count
  );
  if (s.skipped_frames) row.footer += std::format(" · 跳过 {} 帧", s.skipped_frames);
  return row;
}

void MonitorModel::update(profiling::RenderSnapshot snapshot) {
  bool gpu = false;
  std::vector<WindowSample> rows;
  rows.reserve(snapshot.windows.size());
  for (auto &window : snapshot.windows) {
    gpu |= window.visible && window.gpu_percent >= 0;
    auto &row = rows.emplace_back(make_sample(window));
    series[row.id].set(std::move(window.history));
  }
  summary.set(
    { std::format("{:.1f}", snapshot.loop_fps),
      std::format("{:.1f}", snapshot.total_fps),
      percent(snapshot.total_cpu_percent),
      gpu ? percent(snapshot.total_gpu_percent) : "--",
      std::format("窗口 · {}", rows.size()) }
  );
  samples.set(std::move(rows));
  if (series.size() > samples.get().size()) {
    std::erase_if(series, [&](const auto &entry) {
      return std::ranges::find(samples.get(), entry.first, &WindowSample::id)
             == samples.get().end();
    });
  }
}

} // namespace music

export namespace music {

ui::dsl::Create Meter(ui::Expression<double> percent) {
  return ui::dsl::Component<ui::components::ProgressBar>()
    .configure([percent](ui::components::ProgressBar &meter) {
      auto refresh = [&meter](double value) {
        const auto &colors = ui::theme::theme().colors;
        auto tint = value < 60. ? colors.success : value < 90. ? colors.warning : colors.danger;
        meter.set_colors(colors.track, tint);
        meter.set_progress(static_cast<float>(value * .01));
      };
      meter.bind(percent, refresh);
      meter.connect(ui::theme::theme_changed(), [refresh, percent](const auto &) {
        refresh(percent.get());
      });
    })
    .take();
}

ui::dsl::Create FrameHistory(ui::Expression<std::string> channel) {
  return ui::dsl::Component<ui::components::Sparkline>()
    .configure([channel](ui::components::Sparkline &line) {
      line.set_reference(16.7f);
      auto recolor = [&line](const ui::theme::Theme &theme) {
        const auto &c = theme.colors;
        line.set_colors(c.chart_line, c.chart_fill, c.chart_grid, c.chart_reference);
      };
      recolor(ui::theme::theme());
      line.connect(ui::theme::theme_changed(), recolor);
      // 图表在带稳定主键的窗口卡片内，移除卡片时自动断开对采样数组的订阅。
      line.bind(monitor_model().series.at(channel.get()), [&line](const auto &values) {
        line.set_samples(values);
      });
    })
    .take();
}

} // namespace music
