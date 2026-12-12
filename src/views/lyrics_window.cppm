//
// Created by yuri on 2026/12/10.
//

export module lyrics_window;

import std;
import models;
import player;
import qq_music_api;
import yuri.core;
import yuri.glfw;
import yuri.skia;
import yuri.ui;

using namespace skia;
using namespace glfw;
using namespace ui;
using namespace ui::layout;
using namespace ui::render;
using namespace ui::components;

constexpr std::string_view kWindowTitle = "桌面歌词";  // 窗口标题
constexpr std::string_view kIdleText = "桌面歌词";     // 尚未播放时显示的占位文字
constexpr std::string_view kEllipsis = "…";            // 文字放不下时的省略号
constexpr std::string_view kMenuLarger = "字号增大";   // 菜单项：增大字号
constexpr std::string_view kMenuSmaller = "字号减小";  // 菜单项：减小字号
constexpr std::string_view kMenuHide = "隐藏桌面歌词"; // 菜单项：隐藏桌面歌词
constexpr float kHorizontalPadding = 28.0f;            // 歌词与面板左右边缘的间距
constexpr float kVerticalPadding = 16.0f;              // 歌词与面板上下边缘的间距
constexpr float kCharsPerLine = 14.0f;    // 默认字号下一行的宽度（按字号计），决定窗口宽度
constexpr float kMinHeight = 136.0f;      // 窗口最小高度，保证右键菜单完整显示
constexpr float kDefaultFontSize = 40.0f; // 歌词默认字号
constexpr float kMinFontSize = 24.0f;     // 歌词最小字号
constexpr float kMaxFontSize = 72.0f;     // 歌词最大字号
constexpr float kFontSizeStep = 2.0f;     // 每次调整的字号变化量
constexpr float kShrinkLimit = 0.5f;      // 文字过长时字号最多缩小的比例
constexpr float kFitTolerance = 0.5f;     // 缩放后宽度与可用宽度相差不到这个值（像素）时视为放得下
constexpr float kOutlineWidth = 4.0f;     // 歌词描边宽度
constexpr float kRadius = 18.0f;          // 面板圆角
constexpr float kBottomGap = 64.0f;       // 初始位置与屏幕工作区底部的距离
constexpr float kInitialWidth = kHorizontalPadding * 2.0f + kDefaultFontSize * kCharsPerLine;
constexpr float kInitialHeight = kMinHeight;      // 创建窗口时的尺寸，创建后按字号重新计算
constexpr std::uint64_t kSyncIntervalMs = 50;     // 播放时同步歌词的间隔，单位为毫秒
constexpr SkColor kTextFill = skia_colors::white; // 歌词填充颜色
constexpr SkColor kOutline = ColorFromARGB(200, 22, 26, 34); // 歌词描边颜色
constexpr SkColor kBaseFill = ColorFromARGB(1, 0, 0, 0); // 平时几乎透明的面板底色，让面板能接收鼠标
constexpr SkColor kHoverFill = ColorFromARGB(46, 20, 26, 36);      // 悬浮时的面板底色
constexpr SkColor kHoverBorder = ColorFromARGB(64, 255, 255, 255); // 悬浮时的面板边框颜色
constexpr glfw::WindowHints kWindowHints {
  .decorated = false,
  .resizable = false,
  .floating = true,
  .focus_on_show = false,
  .tool_window = true,
}; // 桌面歌词窗口的原生样式

/** 绘制当前这一行歌词的歌词视图。 */
class LyricsView final : public Widget {
public:
  /**
   * 创建歌词视图。
   * @param parent 父控件
   */
  explicit LyricsView(Widget *parent);

  /**
   * 更新当前显示的歌词。
   * @param text 当前这一行歌词
   * @return 歌词是否发生变化
   */
  bool set_text(std::string_view text);

  /**
   * 调整歌词字号，并限制在允许范围内。
   * @param delta 字号变化量
   */
  void adjust_font_size(float delta);

  /**
   * 计算完整显示当前字号的一行歌词所需的窗口尺寸。
   * @return 所需尺寸
   */
  [[nodiscard]] SkSize required_size() const;

  /**
   * 悬浮时先绘制面板，再绘制居中的当前这一行歌词。
   * @param canvas 目标画布
   */
  void paint(SkCanvas *canvas) override;

private:
  std::string text_;                   // 当前这一行歌词
  float font_size_ = kDefaultFontSize; // 歌词字号
};

/** 透明置顶的桌面歌词窗口，随播放显示当前这一行歌词，尺寸只随字号变化。 */
export class LyricsWindow final : public glfw::TransparentWindow {
public:
  /** 创建桌面歌词窗口，窗口初始隐藏并停在屏幕工作区的底部居中。 */
  LyricsWindow();

  /** 停止进度同步任务。 */
  ~LyricsWindow() override;

  Signal<bool> visibility_changed; // 桌面歌词显示状态变化事件

  /**
   * 切换桌面歌词的显示状态。
   * @return 切换后是否显示
   */
  bool toggle();

  /** 窗口尺寸变化后让歌词视图填满窗口。 */
  void layout_children() override;

protected:
  /**
   * 按下左键开始拖动窗口。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_left_pressed(float x, float y) override;

  /**
   * 松开左键结束拖动。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_left_released(float x, float y) override;

  /**
   * 拖动过程中让窗口跟随鼠标，其余时候在面板上显示移动光标。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_move(float x, float y) override;

  /**
   * 鼠标进入时切换为移动光标。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_enter(float x, float y) override;

  /**
   * 鼠标移出时恢复默认光标。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_leave(float x, float y) override;

  /**
   * 按下右键弹出菜单。
   * @param x 鼠标相对窗口的横坐标
   * @param y 鼠标相对窗口的纵坐标
   */
  void on_mouse_right_pressed(float x, float y) override;

  /**
   * 滚动滚轮调整字号。
   * @param delta_x 横向滚动量
   * @param delta_y 纵向滚动量，正值调大字号
   */
  void on_mouse_wheel(float delta_x, float delta_y) override;

private:
  /**
   * 切歌后更新歌曲信息并加载歌词。
   * @param song 播放器报告的歌曲
   */
  void on_song_changed(const std::shared_ptr<const SongInfo> &song);

  /**
   * 播放状态变化后重新同步歌词和定时器。
   * @param state 播放器报告的状态
   */
  void on_state_changed(player::PlaybackState state);

  /**
   * 在后台加载歌曲歌词。
   * @param song 正在播放的歌曲
   */
  void load_lyrics(const SongInfo &song);

  /** 按播放进度刷新当前这一行歌词。 */
  void sync_position();

  /** 按显示状态和播放状态启停进度同步。 */
  void sync_ticker();

  /** 停止进度同步任务，已交给线程池的最后一次触发由存活标记挡下。 */
  void stop_ticker();

  /** 字号变化后按字号调整窗口尺寸，并保持窗口中心不动。 */
  void resize_for_font() const;

  /**
   * 处理右键菜单点击。
   * @param index 菜单项索引
   */
  void on_menu_clicked(std::size_t index);

  LyricsView *view_;                              // 歌词视图
  ContextMenu *menu_;                             // 右键菜单
  std::optional<std::uint32_t> ticker_;           // 播放时同步歌词的定时任务
  std::vector<qqmusic_api::song::LrcLine> lines_; // 当前歌曲按时间排序的歌词
  std::string song_text_;                         // 歌曲标题与歌手，没有歌词时显示
  std::uint64_t request_id_ = 0;                  // 歌词请求序号，用于丢弃切歌后迟到的结果
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的窗口存活标记
  SkPoint drag_offset_ {};                                    // 按下鼠标时鼠标相对窗口的位置
  bool dragging_ = false;                                     // 是否正在拖动窗口
  bool shown_ = false;                                        // 桌面歌词是否显示
};

/**
 * 创建用于歌词的字体，关闭字形微调，保证描边和缩放后的边缘平滑。
 * @param source 字体来源
 * @param size 字号
 * @return 歌词字体
 */
SkFont make_lyric_font(const SkFont &source, const float size) {
  auto font = source;
  font.setSize(size);
  font.setHinting(SkFontHinting::kNone);
  font.setEdging(SkFont::Edging::kAntiAlias);
  font.setSubpixel(true);
  font.setLinearMetrics(true);
  return font;
}

/**
 * 测量单行文字的宽度。
 * @param font 用于测量的字体
 * @param text 文字
 * @return 文字宽度
 */
float text_width(const SkFont &font, const std::string_view text) {
  return font.measureText(text.data(), text.size(), SkTextEncoding::kUTF8);
}

/**
 * 返回一行文字的高度，不含行距。
 * @param font 字体
 * @return 行高
 */
float line_height(const SkFont &font) {
  SkFontMetrics metrics {};
  font.getMetrics(&metrics);
  return metrics.fDescent - metrics.fAscent;
}

/**
 * 返回文字不超过可用宽度时的字号，过长时等比缩小。
 * @param base 基准字号
 * @param source 字体来源
 * @param text 文字
 * @param available_width 可用宽度
 * @return 适配后的字号
 */
float fitted_font_size(
  const float base,
  const SkFont &source,
  const std::string_view text,
  const float available_width
) {
  const auto width = text_width(make_lyric_font(source, base), text);
  if (width <= available_width || width <= 0.0f) {
    return base;
  }
  return std::max(base * kShrinkLimit, base * available_width / width);
}

/**
 * 返回不超过可用宽度的文字，放不下时截断并以省略号结尾。
 * @param font 用于测量的字体
 * @param text 文字
 * @param available_width 可用宽度
 * @return 实际绘制的文字
 */
std::string
elided_text(const SkFont &font, const std::string_view text, const float available_width) {
  const auto ellipsis_width = text_width(font, kEllipsis);
  if (ellipsis_width > available_width) {
    return {};
  }

  // 记录每个 UTF-8 字符的起始字节，保证不会截断在字符中间
  std::vector<std::size_t> starts;
  for (std::size_t index = 0; index < text.size(); ++index) {
    if ((static_cast<unsigned char>(text[index]) & 0xC0) != 0x80) {
      starts.push_back(index);
    }
  }

  // 二分查找带上省略号后仍能放下的最多字符数，空文字一定放得下
  const auto fits = [&](const std::size_t count) {
    const auto end = count < starts.size() ? starts[count] : text.size();
    return text_width(font, text.substr(0, end)) + ellipsis_width <= available_width;
  };
  std::size_t low = 0;
  std::size_t high = starts.size();
  while (low < high) {
    const auto mid = (low + high + 1) / 2;
    if (fits(mid)) {
      low = mid;
    } else {
      high = mid - 1;
    }
  }
  const auto end = low < starts.size() ? starts[low] : text.size();
  return std::format("{}{}", text.substr(0, end), kEllipsis);
}

/**
 * 绘制带描边的单行文字。
 * @param canvas 目标画布
 * @param font 字体
 * @param text 文字
 * @param x 绘制原点横坐标
 * @param baseline 基线纵坐标
 * @param fill 填充颜色
 * @param outline_width 描边宽度
 */
void draw_outlined_text(
  SkCanvas *canvas,
  const SkFont &font,
  const std::string_view text,
  const float x,
  const float baseline,
  const SkColor fill,
  const float outline_width
) {
  if (text.empty()) {
    return;
  }
  const auto blob = SkTextBlob::MakeFromText(text.data(), text.size(), font, SkTextEncoding::kUTF8);
  if (!blob) {
    return;
  }

  // 先画深色描边再画填充，文字在任何桌面背景上都能读清
  SkPaint stroke =
    PaintDesc { .color = kOutline, .strokeWidth = outline_width, .style = SkPaint::kStroke_Style };
  stroke.setStrokeJoin(SkPaint::kRound_Join);
  canvas->drawTextBlob(blob, x, baseline, stroke);
  canvas->drawTextBlob(blob, x, baseline, PaintDesc { .color = fill });
}

LyricsView::LyricsView(Widget *parent) : Widget(parent) {
}

bool LyricsView::set_text(const std::string_view text) {
  if (text_ == text) {
    return false;
  }
  text_ = text;
  return true;
}

void LyricsView::adjust_font_size(const float delta) {
  font_size_ = std::clamp(font_size_ + delta, kMinFontSize, kMaxFontSize);
}

SkSize LyricsView::required_size() const {
  return SkSize::Make(
    kHorizontalPadding * 2.0f + font_size_ * kCharsPerLine,
    std::max(
      kMinHeight,
      kVerticalPadding * 2.0f + line_height(make_lyric_font(font::bold_font, font_size_))
    )
  );
}

void LyricsView::paint(SkCanvas *canvas) {
  const auto base = make_lyric_font(font::bold_font, font_size_);
  const auto font = make_lyric_font(
    base,
    fitted_font_size(
      font_size_, base, text_, std::max(0.0f, width_ - kHorizontalPadding * 2.0f - 2.0f)
    )
  );

  // 面板贴着歌词这一行上下居中，窗口其余区域完全透明
  const auto band = std::min(height_, kVerticalPadding * 2.0f + line_height(base));
  const auto panel = SkRect::MakeXYWH(1.0f, (height_ - band) * 0.5f, width_ - 2.0f, band - 2.0f);
  // 底色的透明度只有 1/255，肉眼看不出来，但整个面板都能接收鼠标
  canvas->drawRoundRect(
    panel, kRadius, kRadius, PaintDesc { .color = hovered_ ? kHoverFill : kBaseFill }
  );
  if (hovered_) {
    // 悬浮时显示边框，提示歌词可以拖动
    canvas->drawRoundRect(
      panel.makeInset(0.5f, 0.5f),
      kRadius,
      kRadius,
      PaintDesc { .color = kHoverBorder, .strokeWidth = 1.0f, .style = SkPaint::kStroke_Style }
    );
  }

  // 文字过长时等比缩小，缩到下限仍放不下时以省略号结尾。
  // 缩放后的宽度与可用宽度只差测量误差时不算放不下，否则会白白丢掉最后一个字
  const auto available_width = std::max(0.0f, panel.width() - kHorizontalPadding * 2.0f);
  const auto text = text_width(font, text_) > available_width + kFitTolerance ?
                      elided_text(font, text_, available_width) :
                      text_;
  // 文字在面板内水平居中，缩小后的文字在这一行里垂直居中
  const auto x = panel.left() + (panel.width() - text_width(font, text)) * 0.5f;
  SkFontMetrics metrics {};
  font.getMetrics(&metrics);
  const auto baseline = panel.top() + (band - line_height(font)) * 0.5f - metrics.fAscent;
  draw_outlined_text(canvas, font, text, x, baseline, kTextFill, kOutlineWidth);
}

LyricsWindow::LyricsWindow() :
  TransparentWindow(
    static_cast<int>(kInitialWidth),
    static_cast<int>(kInitialHeight),
    kWindowTitle,
    kWindowHints
  ),
  view_(new LyricsView(this)),
  menu_(new ContextMenu(
    { ContextMenuItem(std::string(kMenuLarger)),
      ContextMenuItem(std::string(kMenuSmaller)),
      ContextMenuItem(std::string(kMenuHide)) },
    this
  )) {

  connect<&LyricsWindow::on_song_changed>(player::bass24_player().song_changed);
  connect<&LyricsWindow::on_state_changed>(player::bass24_player().state_changed);
  connect<&LyricsWindow::on_menu_clicked>(menu_->item_clicked);

  resize_for_font();
  // 初始停在主屏幕工作区的底部居中
  const auto [area_x, area_y, area_width, area_height] = getPrimaryMonitorWorkarea();
  const auto bounds = native_bounds();
  set_position(
    area_x + (area_width - std::get<2>(bounds)) / 2,
    area_y + area_height - std::get<3>(bounds) - static_cast<int>(kBottomGap)
  );

  if (const auto song = player::bass24_player().current_song()) {
    on_song_changed(song);
  }
}

LyricsWindow::~LyricsWindow() {
  stop_ticker();
}

bool LyricsWindow::toggle() {
  shown_ = !shown_;
  if (shown_) {
    show();
  } else {
    hide();
  }
  sync_position();
  sync_ticker();
  visibility_changed.emit(shown_);
  return shown_;
}

void LyricsWindow::on_mouse_left_pressed(const float x, const float y) {
  // 菜单上的按下由菜单自己处理
  if (menu_->visible() && menu_->contains(x, y)) {
    return;
  }
  // 记录按下时鼠标相对窗口的位置，拖动期间鼠标相对窗口的位置保持不变
  drag_offset_ = SkPoint::Make(x, y);
  dragging_ = true;
}

void LyricsWindow::on_mouse_left_released(float, float) {
  dragging_ = false;
}

void LyricsWindow::on_mouse_move(const float x, const float y) {
  if (!dragging_) {
    if (!menu_->visible()) {
      set_cursor(CursorType::Move);
    }
    return;
  }

  const auto bounds = native_bounds();
  const auto next_x = std::lround(std::get<0>(bounds) + x - drag_offset_.x());
  const auto next_y = std::lround(std::get<1>(bounds) + y - drag_offset_.y());
  if (next_x != std::get<0>(bounds) || next_y != std::get<1>(bounds)) {
    set_position(next_x, next_y);
  }
}

void LyricsWindow::on_mouse_enter(float, float) {
  set_cursor(CursorType::Move);
}

void LyricsWindow::on_mouse_leave(float, float) {
  set_cursor(CursorType::Arrow);
}

void LyricsWindow::on_mouse_right_pressed(float, float) {
  menu_->popup_at_cursor();
}

void LyricsWindow::on_mouse_wheel(const float, const float delta_y) {
  if (delta_y == 0.0f) {
    return;
  }
  view_->adjust_font_size(std::copysign(kFontSizeStep, delta_y));
  resize_for_font();
  request_redraw();
}

void LyricsWindow::layout_children() {
  // 歌词视图填满窗口，右键菜单自行定位
  view_->set_geometry(local_bounds());
  Widget::layout_children();
}

void LyricsWindow::on_song_changed(const std::shared_ptr<const SongInfo> &song) {
  if (!song) {
    return;
  }
  song_text_ = std::format("{} - {}", song->title, song->artist);
  load_lyrics(*song);
  sync_position();
}

void LyricsWindow::on_state_changed(const player::PlaybackState) {
  sync_position();
  sync_ticker();
}

void LyricsWindow::load_lyrics(const SongInfo &song) {
  lines_.clear();
  const auto request = ++request_id_;
  thread_manager->addTask([this, lifetime = std::weak_ptr(lifetime_), mid = song.mid, request] {
    std::vector<qqmusic_api::song::LrcLine> lines;
    try {
      lines = qqmusic_api::song::parse_lrc(qqmusic_api::song::get_song_lyrics(mid));
    } catch (const std::exception &error) {
      yuri::warn("加载桌面歌词失败: {}", error.what());
    }
    ui::dispatcher.post([this, lifetime, request, lines = std::move(lines)]() mutable {
      // 窗口已销毁或切歌后迟到的歌词直接丢弃
      if (lifetime.expired() || request != request_id_) {
        return;
      }
      lines_ = std::move(lines);
      sync_position();
    });
  });
}

void LyricsWindow::sync_position() {
  auto &audio = player::bass24_player();
  const auto position_ms = static_cast<std::int64_t>(audio.position() * 1000.0);
  auto text = qqmusic_api::song::line_at(lines_, position_ms);
  // 前奏、间奏和没有歌词时显示歌曲信息，尚未播放时显示占位文字
  if (text.empty()) {
    text = song_text_.empty() ? kIdleText : std::string_view(song_text_);
  }
  // 歌词没变就不重绘，定时器只负责在换行时刷新
  if (view_->set_text(text)) {
    request_redraw();
  }
}

void LyricsWindow::stop_ticker() {
  if (ticker_) {
    timer::cancel(*ticker_);
    ticker_.reset();
  }
}

void LyricsWindow::sync_ticker() {
  // 显示且正在播放或暂停时持续同步歌词，暂停时拖动进度也要能换行
  const auto state = player::bass24_player().state();
  const bool ticking =
    shown_ && (state == player::PlaybackState::playing || state == player::PlaybackState::paused);
  if (!ticking) {
    stop_ticker();
    return;
  }
  if (ticker_) {
    return;
  }
  // 定时任务在后台线程触发，回到 UI 线程后才能访问窗口
  ticker_ = timer::interval(kSyncIntervalMs, [this, lifetime = std::weak_ptr(lifetime_)] {
    ui::dispatcher.post([this, lifetime] {
      if (!lifetime.expired()) {
        sync_position();
      }
    });
  });
}

void LyricsWindow::resize_for_font() const {
  // 窗口尺寸只随字号变化，播放中切换歌词不会重建渲染目标
  const auto [left, top, old_width, old_height] = native_bounds();
  const auto required = view_->required_size();
  set_content_size(
    static_cast<int>(std::ceil(required.width())), static_cast<int>(std::ceil(required.height()))
  );
  if (dragging_) {
    // 拖动过程中保持左上角不动
    return;
  }
  const auto [new_left, new_top, new_width, new_height] = native_bounds();
  set_position(left + (old_width - new_width) / 2, top + (old_height - new_height) / 2);
}

void LyricsWindow::on_menu_clicked(const std::size_t index) {
  switch (index) {
    case 0: view_->adjust_font_size(kFontSizeStep); break;
    case 1: view_->adjust_font_size(-kFontSizeStep); break;
    default: toggle(); return;
  }
  resize_for_font();
  request_redraw();
  // 菜单关闭后鼠标仍在歌词上，恢复移动光标
  set_cursor(CursorType::Move);
}
