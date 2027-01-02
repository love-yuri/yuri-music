export module performance_window;

import std;
import yuri.core;
import yuri.ui;
import yuri.views.pages.performance;
import music.metrics;

using namespace yuri;

constexpr std::uint64_t kSampleIntervalMs = 200;

/** 监测窗口只管理原生窗口、采样和订阅的生命周期。 */
export class PerformanceWindow final : public ui::Window {
public:
  explicit PerformanceWindow(int width = 460, int height = 720);
  ~PerformanceWindow() override;

private:
  void sample_stats();
  void stop_sampler();
  void stop_monitoring();
  std::optional<std::uint32_t> sampler_;
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>();
  bool monitoring_ = false;
};

PerformanceWindow::PerformanceWindow(const int width, const int height) :
  Window(width, height, "渲染性能") {
  auto refresh = [this](const ui::theme::Theme &theme) {
    set_background(theme.colors.page);
    native_window().set_dark_title_bar(theme.dark);
  };
  refresh(ui::theme::theme());
  connect(ui::theme::theme_changed(), refresh);
  // 窄于设计宽度会截断汇总列和帧率，限制原生窗口的最小尺寸
  set_size_limits(420, 680);
  content().set_layout(new ui::layout::LayersLayout());
  ui::dsl::mount_into(content(), views::pages::performance::create_performance());
  auto *const notifications = new ui::components::NotificationContainer();
  notifications->set_margin(ui::layout::Insets(18.f, 16.f));
  add_overlay(notifications, { .layer = ui::OverlayLayer::Notification });
  sample_stats();

  // 定时任务在后台线程触发，回到 UI 线程后才能更新视图模型
  sampler_ = timer::interval(kSampleIntervalMs, [this, lifetime = std::weak_ptr(lifetime_)] {
    ui::dispatcher.post([this, lifetime] {
      if (!lifetime.expired()) {
        sample_stats();
      }
    });
  });
  profiling::render_stats->begin_monitoring();
  monitoring_ = true;

  connect<&PerformanceWindow::stop_monitoring>(closed);
}

PerformanceWindow::~PerformanceWindow() {
  stop_monitoring();
}

void PerformanceWindow::stop_monitoring() {
  stop_sampler();
  lifetime_.reset();
  if (monitoring_) {
    profiling::render_stats->end_monitoring();
    monitoring_ = false;
    music::monitor_model().clear();
  }
}

void PerformanceWindow::stop_sampler() {
  if (sampler_) {
    timer::cancel(*sampler_);
    sampler_.reset();
  }
}

void PerformanceWindow::sample_stats() {
  music::monitor_model().update(profiling::render_stats->snapshot());
}
