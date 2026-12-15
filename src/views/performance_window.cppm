//
// 渲染性能监测窗口
//
export module performance_window;

import std;
import yuri.core;
import yuri.graphics;
import yuri.ui;

using namespace yuri;

using namespace graphics;
using namespace ui::layout;
using ui::Property;
using ui::Widget;
using namespace ui::components;

namespace dsl = ui::dsl;
namespace theme = ui::theme;

constexpr float kCardHeight = 200.0f;            // 单个窗口卡片高度
constexpr float kCardListHeight = 410.0f;        // 卡片滚动区域的最小高度
constexpr float kCardRadius = 14.0f;             // 卡片圆角
constexpr float kPanelRadius = 16.0f;            // 汇总面板圆角
constexpr float kFrameBudgetMs = 16.7f;          // 60 FPS 的帧预算
constexpr std::uint64_t kSampleIntervalMs = 200; // 采样间隔，单位为毫秒
constexpr std::string_view kFooterHint = "空闲帧：无布局、动画和输入的纯重绘帧 · 每 200 ms 采样";

/** 帧率展示值。 */
struct FpsValue {
  double fps = 0.0;    // 最近一秒帧率
  bool active = false; // 最近一秒是否有新帧

  /** 比较帧率和活动状态是否相同。 */
  bool operator==(const FpsValue &) const = default;
};

/** 平均和峰值帧耗时。 */
struct FrameMetrics {
  double average_ms = 0.0; // 平均耗时
  double peak_ms = 0.0;    // 峰值耗时

  /** 比较耗时是否相同。 */
  bool operator==(const FrameMetrics &) const = default;
};

/** 帧耗时分解。 */
struct FrameBreakdown {
  double layout_ms = 0.0;  // 布局耗时
  double render_ms = 0.0;  // 绘制耗时
  double record_ms = 0.0;  // 后端录制与提交
  double acquire_ms = 0.0; // 取帧等待
  double present_ms = 0.0; // 呈现耗时
  bool active = false;     // 最近一秒是否有新帧

  /** 比较耗时分解是否相同。 */
  bool operator==(const FrameBreakdown &) const = default;
};

/** GPU 占用展示值。 */
struct GpuValue {
  double percent = 0.0; // GPU 占用比例
  double ms = 0.0;      // GPU 帧耗时

  /** 比较占用和耗时是否相同。 */
  bool operator==(const GpuValue &) const = default;
};

/** 空闲帧和累计帧展示值。 */
struct FrameFooter {
  std::uint64_t idle = 0;    // 最近一秒空闲帧数
  std::uint64_t sampled = 0; // 最近一秒采样帧数
  double idle_ratio = 0.0;   // 空闲帧占比
  std::uint64_t total = 0;   // 累计帧数
  std::uint64_t skipped = 0; // 累计跳过帧数
  bool active = false;       // 最近一秒是否有新帧

  /** 比较统计值是否相同。 */
  bool operator==(const FrameFooter &) const = default;
};

/**
 * 根据每帧耗时选择强调色。
 * @param colors 主题颜色
 * @param frame_ms 每帧耗时
 * @return 强调色
 */
Color performance_color(const theme::ColorTokens &colors, double frame_ms);

/**
 * 根据占用率选择强调色。
 * @param colors 主题颜色
 * @param percent 占用率
 * @return 强调色
 */
Color usage_color(const theme::ColorTokens &colors, double percent);

/**
 * 格式化帧率。
 * @param value 帧率展示值
 * @return 展示文字
 */
std::string format_fps(const FpsValue &value);

/**
 * 格式化帧耗时。
 * @param value 耗时展示值
 * @return 展示文字
 */
std::string format_frame_metrics(const FrameMetrics &value);

/**
 * 格式化耗时分解。
 * @param value 耗时分解展示值
 * @return 展示文字
 */
std::string format_breakdown(const FrameBreakdown &value);

/**
 * 格式化占用百分比。
 * @param value 百分比
 * @return 展示文字
 */
std::string format_percent(double value);

/**
 * 格式化可选占用百分比。
 * @param value 百分比，空值表示不可用
 * @return 展示文字
 */
std::string format_optional_percent(const std::optional<double> &value);

/**
 * 格式化 GPU 占用。
 * @param value GPU 占用展示值，空值表示不可用
 * @return 展示文字
 */
std::string format_gpu(const std::optional<GpuValue> &value);

/**
 * 格式化空闲帧统计。
 * @param value 空闲帧展示值
 * @return 展示文字
 */
std::string format_footer(const FrameFooter &value);

/**
 * 创建普通文字节点。
 * @param text 文字内容
 * @param size 字号
 * @param color 文字颜色
 * @return 文字节点
 */
ui::dsl::TextNode make_label(std::string_view text, float size, Color color);

/**
 * 创建绑定到字符串属性的文字节点。
 * @param text 属性来源，生命周期须长于控件
 * @param size 字号
 * @param color 文字颜色
 * @return 文字节点
 */
ui::dsl::TextNode make_bound_label(Property<std::string> &text, float size, Color color);

/**
 * 创建绑定到任意属性并使用格式化函数的文字节点。
 * @tparam T 属性值类型
 * @tparam Formatter 格式化函数类型
 * @param text 属性来源，生命周期须长于控件
 * @param size 字号
 * @param color 文字颜色
 * @param formatter 格式化函数
 * @return 文字节点
 */
template <typename T, typename Formatter>
ui::dsl::TextNode
make_bound_label(Property<T> &text, float size, Color color, Formatter formatter) {
  return dsl::Label("").text(text, formatter).size(size).color(color);
}

/**
 * 创建名称、进度条和数值组成的指标行。
 * @tparam T 数值属性类型
 * @tparam Formatter 格式化函数类型
 * @param name 指标名称
 * @param value 数值属性
 * @param formatter 数值格式化函数
 * @param ratio 进度比例属性
 * @param color 进度颜色属性
 * @param colors 主题颜色
 * @return 水平排列的指标行
 */
template <typename T, typename Formatter>
ui::dsl::BoxNode make_meter_row(
  std::string_view name,
  Property<T> &value,
  Formatter formatter,
  Property<float> &ratio,
  Property<Color> &color,
  const theme::ColorTokens &colors
) {
  return dsl::HBox().spacing(8.0f).children(
    make_label(name, 10.0f, colors.text_muted)
      .width(30.0f)
      .halignment(HorizontalAlignment::Left)
      .valignment(VerticalAlignment::Center),
    dsl::ProgressBar()
      .progress(ratio)
      .fill(color)
      .colors(colors.track, colors.success)
      .height(5.0f)
      .valignment(VerticalAlignment::Center),
    make_bound_label(value, 11.0f, colors.text_body, formatter)
      .width(108.0f)
      .content_align(Alignment::CenterRight)
      .halignment(HorizontalAlignment::Right)
      .valignment(VerticalAlignment::Center)
  );
}

/**
 * 创建汇总面板中的单个指标单元。
 * @tparam T 数值属性类型
 * @tparam Formatter 格式化函数类型
 * @param caption 指标名称
 * @param value 数值属性
 * @param formatter 数值格式化函数
 * @param colors 主题颜色
 * @return 垂直排列的指标单元
 */
template <typename T, typename Formatter>
ui::dsl::BoxNode make_kpi_cell(
  std::string_view caption,
  Property<T> &value,
  Formatter formatter,
  const theme::ColorTokens &colors
) {
  return dsl::VBox(Alignment::Top)
    .spacing(12.0f)
    .children(
      make_label(caption, 11.0f, colors.text_muted).content_align(Alignment::Center),
      make_bound_label(value, 24.0f, colors.text_title, formatter).content_align(Alignment::Center)
    );
}

/** 单个窗口卡片的视图模型。 */
class WindowCardModel final {
public:
  /**
   * 按窗口统计刷新全部属性。
   * @param stats 单个窗口的性能快照
   * @param colors 主题颜色
   */
  void update(const profiling::WindowStats &stats, const theme::ColorTokens &colors);

  Property<std::string> title { "窗口" };   // 窗口标题
  Property<std::string> meta { "" };        // 尺寸和可见状态
  Property<FpsValue> fps {};                // 帧率
  Property<FrameMetrics> frame_metrics {};  // 平均和峰值帧耗时
  Property<FrameBreakdown> breakdown {};    // 帧耗时分解
  Property<double> cpu_percent {};          // CPU 占用
  Property<std::optional<GpuValue>> gpu {}; // GPU 占用
  Property<FrameFooter> footer {};          // 空闲帧和累计帧
  Property<float> cpu_ratio {};             // CPU 进度
  Property<float> gpu_ratio {};             // GPU 进度
  Property<Color> cpu_color {};             // CPU 进度颜色
  Property<Color> gpu_color {};             // GPU 进度颜色
  Property<Color> fps_color {};             // 帧率颜色
  Property<std::vector<float>> history {};  // 帧耗时曲线
};

/** 汇总面板的视图模型。 */
class SummaryModel final {
public:
  /**
   * 按快照刷新汇总指标。
   * @param snapshot 渲染性能快照
   */
  void update(const profiling::RenderSnapshot &snapshot);

  Property<double> loop_fps {};           // 应用循环帧率
  Property<double> total_fps {};          // 所有窗口帧率总和
  Property<double> cpu {};                // 所有窗口 CPU 占用
  Property<std::optional<double>> gpu {}; // 所有窗口 GPU 占用
};

/** 使用组合控件搭建的单个窗口性能卡片。 */
class WindowCard final : public Border {
public:
  /**
   * 创建窗口性能卡片。
   * @param parent 父控件
   * @param colors 主题颜色
   */
  WindowCard(Widget *parent, const theme::ColorTokens &colors);

  /**
   * 按窗口统计刷新卡片。
   * @param stats 单个窗口的性能快照
   */
  void update(const profiling::WindowStats &stats);

private:
  /** 组合标题、指标、进度条和曲线。 */
  ui::dsl::BoxNode build_content();

  theme::ColorTokens colors_; // 主题颜色
  WindowCardModel model_;     // 卡片视图模型
};

/** 实时展示所有窗口渲染性能的监测窗口。 */
export class PerformanceWindow final : public ui::Window {
public:
  /**
   * 创建性能监测窗口。
   * @param width 窗口宽度
   * @param height 窗口高度
   */
  explicit PerformanceWindow(int width = 420, int height = 720);

  /** 停止采样并结束性能监控订阅。 */
  ~PerformanceWindow() override;

private:
  /** 组合标题、汇总、窗口卡片和页脚。 */
  void setup_ui();

  /** 采样一次渲染统计并写入视图模型。 */
  void sample_stats();

  /** 停止采样任务，已交给线程池的最后一次触发由存活标记挡下。 */
  void stop_sampler();

  /**
   * 按快照同步窗口卡片。
   * @param snapshot 渲染性能快照
   */
  void sync_cards(const profiling::RenderSnapshot &snapshot);

  /** 组合标题行和采样状态。 */
  ui::dsl::BoxNode build_header();

  /** 组合四列汇总指标。 */
  ui::dsl::BorderNode build_summary();

  theme::Theme theme_ = theme::dark_theme();                    // 工具窗口主题
  SummaryModel summary_;                                        // 汇总视图模型
  Property<std::string> section_text_ { "正在渲染的窗口 · 0" }; // 卡片区标题
  ScrollArea *card_scroll_ = nullptr;                           // 卡片滚动容器
  KeyedRepeater *card_repeater_ = nullptr;                      // 卡片列表
  std::optional<std::uint32_t> sampler_;                        // 采样定时任务
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>();   // 延迟任务使用的窗口存活标记
  Scope events_;                                                // 本窗口拥有的信号连接
  bool monitoring_ = false;                                     // 是否已订阅性能监控
};

Color performance_color(const theme::ColorTokens &colors, const double frame_ms) {
  if (frame_ms <= 8.0) {
    return colors.success;
  }
  if (frame_ms <= kFrameBudgetMs) {
    return colors.warning;
  }
  return colors.danger;
}

Color usage_color(const theme::ColorTokens &colors, const double percent) {
  if (percent < 60.0) {
    return colors.success;
  }
  if (percent < 90.0) {
    return colors.warning;
  }
  return colors.danger;
}

std::string format_fps(const FpsValue &value) {
  if (!value.active) {
    return "空闲";
  }
  if (value.fps <= 0.0) {
    return "-- FPS";
  }
  return std::format("{:.1f} FPS", value.fps);
}

std::string format_frame_metrics(const FrameMetrics &value) {
  if (value.average_ms <= 0.0) {
    return "-- ms";
  }
  return std::format("平均 {:.2f} ms · 峰值 {:.2f} ms", value.average_ms, value.peak_ms);
}

std::string format_breakdown(const FrameBreakdown &value) {
  if (!value.active) {
    return "—";
  }
  return std::format(
    "取帧 {:.2f} · 布局 {:.2f} · 绘制 {:.2f} · 录制 {:.2f} · 呈现 {:.2f} ms",
    value.acquire_ms,
    value.layout_ms,
    value.render_ms,
    value.record_ms,
    value.present_ms
  );
}

std::string format_percent(const double value) {
  return std::format("{:.0f}%", value);
}

std::string format_optional_percent(const std::optional<double> &value) {
  return value ? format_percent(*value) : "--";
}

std::string format_gpu(const std::optional<GpuValue> &value) {
  if (!value) {
    return "不可用";
  }
  return std::format("{:.0f}% · {:.2f} ms", value->percent, value->ms);
}

std::string format_footer(const FrameFooter &value) {
  if (!value.active) {
    return "最近 1 秒无新帧";
  }

  std::string skipped;
  if (value.skipped > 0) {
    skipped = std::format(" · 跳过 {} 帧", value.skipped);
  }
  return std::format(
    "空闲帧 {}/{}（{:.0f}%） · 累计 {} 帧{}",
    value.idle,
    value.sampled,
    value.idle_ratio * 100.0,
    value.total,
    skipped
  );
}

ui::dsl::TextNode make_label(const std::string_view text, const float size, const Color color) {
  return dsl::Label(text).size(size).color(color);
}

ui::dsl::TextNode
make_bound_label(Property<std::string> &text, const float size, const Color color) {
  return dsl::Label("").text(text).size(size).color(color);
}

void WindowCardModel::update(
  const profiling::WindowStats &stats,
  const theme::ColorTokens &colors
) {
  title.set(stats.title.empty() ? "未命名窗口" : stats.title);
  meta.set(
    std::format(
      "{}{} × {} · {} 次绘制 · {} 层 · {} KiB",
      stats.visible ? "" : "已隐藏 · ",
      stats.width,
      stats.height,
      stats.counters.draw_calls,
      stats.counters.layer_count,
      stats.counters.upload_bytes / 1024
    )
  );

  fps.set({ stats.fps, stats.active });
  fps_color.set(stats.active ? performance_color(colors, stats.frame_ms) : colors.text_muted);
  frame_metrics.set(
    {
      stats.active ? stats.frame_ms : 0.0,
      stats.active ? stats.max_frame_ms : 0.0,
    }
  );
  breakdown.set(
    {
      stats.layout_ms,
      stats.render_ms,
      stats.record_ms,
      stats.acquire_ms,
      stats.present_ms,
      stats.active,
    }
  );

  cpu_percent.set(stats.cpu_percent);
  cpu_ratio.set(std::clamp(static_cast<float>(stats.cpu_percent / 100.0), 0.0f, 1.0f));
  cpu_color.set(usage_color(colors, stats.cpu_percent));

  if (stats.gpu_percent >= 0.0 && stats.gpu_ms >= 0.0) {
    gpu.set(GpuValue { stats.gpu_percent, stats.gpu_ms });
    gpu_ratio.set(std::clamp(static_cast<float>(stats.gpu_percent / 100.0), 0.0f, 1.0f));
    gpu_color.set(usage_color(colors, stats.gpu_percent));
  } else {
    gpu.set(std::nullopt);
    gpu_ratio.set(0.0f);
    gpu_color.set(colors.text_muted);
  }

  footer.set(
    {
      stats.idle_frame_count,
      stats.sampled_frames,
      stats.idle_ratio,
      stats.frame_count,
      stats.skipped_frames,
      stats.active,
    }
  );
  history.set(stats.history);
}

void SummaryModel::update(const profiling::RenderSnapshot &snapshot) {
  loop_fps.set(snapshot.loop_fps);
  total_fps.set(snapshot.total_fps);
  cpu.set(snapshot.total_cpu_percent);

  const bool has_gpu =
    std::ranges::any_of(snapshot.windows, [](const profiling::WindowStats &stats) {
      return stats.visible && stats.gpu_percent >= 0.0;
    });
  if (has_gpu) {
    gpu.set(std::optional<double> { snapshot.total_gpu_percent });
  } else {
    gpu.set(std::nullopt);
  }
}

WindowCard::WindowCard(Widget *parent, const theme::ColorTokens &colors) :
  Border(parent), colors_(colors) {
  set_background(colors_.card);
  set_border(colors_.border, 1.0f);
  set_radius(kCardRadius);
  set_padding(Insets(16.0f, 14.0f));
  set_fixed_height(kCardHeight);
  // 通过 Border 的布局插入内容，保留卡片内边距
  dsl::mount_into(*this, build_content());
}

void WindowCard::update(const profiling::WindowStats &stats) {
  model_.update(stats, colors_);
}

ui::dsl::BoxNode WindowCard::build_content() {
  return dsl::VBox(Alignment::Top)
    .spacing(4.0f)
    .children(
      dsl::HBox().spacing(8.0f).children(
        make_bound_label(model_.title, 15.0f, colors_.text_title),
        make_bound_label(model_.meta, 10.0f, colors_.text_body)
          .content_align(Alignment::CenterRight)
          .halignment(HorizontalAlignment::Right)
      ),
      dsl::HBox().spacing(8.0f).children(
        make_bound_label(model_.fps, 30.0f, colors_.text_muted, format_fps)
          .bind([this](Widget &widget) {
            auto *label = static_cast<Label *>(&widget);
            return model_.fps_color.bind([label](const Color color) {
              label->set_color(color);
            });
          }),
        make_bound_label(model_.frame_metrics, 11.0f, colors_.text_body, format_frame_metrics)
          .min_width(80.0f)
          .content_align(Alignment::CenterRight)
          .halignment(HorizontalAlignment::Right)
          .valignment(VerticalAlignment::Center)
      ),
      make_bound_label(model_.breakdown, 11.0f, colors_.text_muted, format_breakdown),
      make_meter_row(
        "CPU", model_.cpu_percent, format_percent, model_.cpu_ratio, model_.cpu_color, colors_
      ),
      make_meter_row("GPU", model_.gpu, format_gpu, model_.gpu_ratio, model_.gpu_color, colors_),
      dsl::Sparkline()
        .samples(model_.history)
        .reference(kFrameBudgetMs)
        .colors(colors_.chart_line, colors_.chart_fill, colors_.chart_grid, colors_.chart_reference)
        .height(38.0f),
      make_bound_label(model_.footer, 10.0f, colors_.text_muted, format_footer)
    );
}

PerformanceWindow::PerformanceWindow(const int width, const int height) :
  ui::Window(width, height, "渲染性能") {
  set_background(theme_.colors.page);
  // 窄于设计宽度会截断汇总列和帧率，限制原生窗口的最小尺寸
  set_size_limits(420, 680);
  native_window().set_dark_title_bar(true);
  setup_ui();
  // 通知挂在窗口的覆盖层上，颜色跟随工具窗口的深色主题
  auto *const notifications = new NotificationContainer(theme_.colors);
  notifications->set_margin(Insets(18.0f, 16.0f));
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

  events_.store(closed.connect([this] {
    stop_sampler();
    if (monitoring_) {
      profiling::render_stats->end_monitoring();
      monitoring_ = false;
    }
  }));
}

PerformanceWindow::~PerformanceWindow() {
  stop_sampler();
  if (monitoring_) {
    profiling::render_stats->end_monitoring();
    monitoring_ = false;
  }
}

void PerformanceWindow::stop_sampler() {
  if (sampler_) {
    timer::cancel(*sampler_);
    sampler_.reset();
  }
}

void PerformanceWindow::setup_ui() {
  dsl::VBox()
    .children(
      dsl::Border()
        .padding(18.0f, 14.0f)
        .children(
          dsl::VBox().spacing(10.0f).children(
            build_header().valignment(VerticalAlignment::Top),
            dsl::Divider()
              .color(theme_.colors.border)
              .thickness(1.0f)
              .valignment(VerticalAlignment::Top),
            build_summary().valignment(VerticalAlignment::Top),
            make_bound_label(section_text_, 12.0f, theme_.colors.text_body)
              .valignment(VerticalAlignment::Top),
            dsl::ScrollArea()
              .spacing(10.0f)
              .padding(Insets(0.0f, 0.0f, 6.0f, 0.0f))
              .ref(card_scroll_)
              .height(kCardListHeight),
            make_label(kFooterHint, 10.0f, theme_.colors.text_muted)
              .valignment(VerticalAlignment::Top)
          )
        )
    )
    .mount(&content());

  card_repeater_ = new KeyedRepeater(
    [this](Widget &parent) {
      return new WindowCard(&parent, theme_.colors);
    },
    card_scroll_
  );
  card_repeater_->set_spacing(10.0f);
}

ui::dsl::BoxNode PerformanceWindow::build_header() {
  return dsl::HBox().spacing(10.0f).children(
    dsl::Border()
      .background(theme_.colors.accent)
      .radius(1.5f)
      .fixed_size(3.0f, 24.0f)
      .valignment(VerticalAlignment::Center),
    dsl::VBox(Alignment::Top)
      .spacing(0.0f)
      .children(
        make_label("渲染性能", 24.0f, theme_.colors.text_title),
        make_label("RENDER PERFORMANCE", 10.0f, theme_.colors.text_muted)
      ),
    make_label("● 实时采样 · 5 Hz", 11.0f, theme_.colors.success)
      .width(170.0f)
      .content_align(Alignment::CenterRight)
      .halignment(HorizontalAlignment::Right)
      .valignment(VerticalAlignment::Center)
  );
}

ui::dsl::BorderNode PerformanceWindow::build_summary() {
  return dsl::Border()
    .background(theme_.colors.card)
    .border(theme_.colors.border, 1.0f)
    .radius(kPanelRadius)
    .padding(18.0f, 14.0f)
    .children(
      dsl::Grid(4).spacing(14.0f).children(
        make_kpi_cell(
          "应用 FPS",
          summary_.loop_fps,
          [](const double value) {
            return std::format("{:.1f}", value);
          },
          theme_.colors
        ),
        make_kpi_cell(
          "窗口 FPS",
          summary_.total_fps,
          [](const double value) {
            return std::format("{:.1f}", value);
          },
          theme_.colors
        ),
        make_kpi_cell("CPU 占用", summary_.cpu, format_percent, theme_.colors),
        make_kpi_cell("GPU 占用", summary_.gpu, format_optional_percent, theme_.colors)
      )
    );
}

void PerformanceWindow::sample_stats() {
  const auto snapshot = profiling::render_stats->snapshot();
  summary_.update(snapshot);
  section_text_.set(std::format("正在渲染的窗口 · {}", snapshot.windows.size()));
  sync_cards(snapshot);
}

void PerformanceWindow::sync_cards(const profiling::RenderSnapshot &snapshot) {
  std::vector<KeyedRepeater::Key> keys;
  keys.reserve(snapshot.windows.size());
  for (const auto &stats : snapshot.windows) {
    keys.push_back(stats.id);
  }

  // 列表按主键复用卡片，关闭的窗口会被自动移除
  card_repeater_->set_keys(keys);
  for (const auto &stats : snapshot.windows) {
    auto *const card = static_cast<WindowCard *>(card_repeater_->item(stats.id));
    if (card != nullptr) {
      card->update(stats);
    }
  }
}
