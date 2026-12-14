export module components:player_bar;

import std;
import models;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :player_bar_actions;
import :player_bar_playback_controls;
import :player_bar_style;
import :player_bar_track_info;
import :player_bar_volume_popup;

using namespace yuri;

using namespace graphics;
using namespace ui::animation;
using namespace ui::layout;
using ui::Widget;
using namespace ui::components;
using namespace controls::player_bar;
using ui::render::PaintDesc;

constexpr std::uint64_t kPositionSyncIntervalUs = 100000; // 播放位置同步间隔
constexpr std::uint64_t kPlayingFrameMs = 50;             // 播放中请求新帧的间隔，单位为毫秒
constexpr std::uint64_t kLoadingFrameMs = 33; // 加载图标转动时请求新帧的间隔，单位为毫秒

export namespace components {

/** 组合左侧歌曲信息、中间播放控件和右侧附加操作。 */
class PlayerBar : public Widget {
public:
  /**
   * 创建播放栏，并把音量浮层挂到所属窗口上。
   * @param parent 父控件
   */
  explicit PlayerBar(Widget *parent);

  /** 停止重绘驱动任务并断开播放器订阅。 */
  ~PlayerBar() override;

  Signal<> previous_clicked;          // 上一首
  Signal<> next_clicked;              // 下一首
  Signal<bool> playback_mode_changed; // 是否切换到随机播放
  Signal<> lyrics_clicked;            // 桌面歌词开关点击

  /**
   * 同步桌面歌词开关的选中状态。
   * @param active 桌面歌词是否显示
   */
  void set_lyrics_active(bool active) const;

  /**
   * 点击浮层和音量按钮之外时关闭浮层。
   * @param x 鼠标在窗口中的横坐标
   * @param y 鼠标在窗口中的纵坐标
   */
  void dismiss_volume_popup_at(float x, float y) const;

  /**
   * 绘制播放栏的外层背景。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;

  /**
   * 将入场动画应用到整个播放栏。
   * @param canvas 目标画布
   */
  void render(Canvas *canvas) override;

  /** 更新播放栏子控件和音量浮层的位置。 */
  void layout_children() override;

private:
  /**
   * 更新曲目信息并显示播放栏。
   * @param song 播放器报告的歌曲
   */
  void on_song_changed(const std::shared_ptr<const SongInfo> &song);

  /**
   * 同步播放按钮和进度条。
   * @param state 播放器报告的状态
   */
  void on_state_changed(player::PlaybackState state);

  /** 定时读取当前播放进度。 */
  void sync_playback_position();

  /**
   * 按播放状态启停重绘驱动。窗口只按需重绘：播放中定时请求新帧来推进进度条，
   * 加载中让加载图标转动，其余状态不产生帧。
   */
  void sync_repaint_ticker();

  /** 停止重绘驱动任务，已交给线程池的最后一次触发由存活标记挡下。 */
  void stop_repaint_ticker();

  /** 切换音量浮层的显示状态。 */
  void toggle_volume_popup() const;

  /** 定位窗口上的音量浮层。 */
  void position_volume_popup() const;

  /** 获取播放栏的位置，使用窗口坐标。 */
  [[nodiscard]] Point window_position() const noexcept;

  /** 获取入场动画中的垂直偏移。 */
  [[nodiscard]] float slide_offset() const noexcept;

  /**
   * 更新入场动画进度，在绘制和命中检测中使用相同的内容位置。
   * @param reveal 滑入与淡入进度
   */
  void set_reveal(float reveal) noexcept;

  Widget *content_;                             // 随入场动画移动的控件容器
  TrackInfo *track_;                            // 左侧歌曲信息
  PlaybackControls *controls_;                  // 中间播放控件
  PlayerActions *actions_;                      // 右侧桌面歌词等附加操作
  VolumeSliderPopup *volume_popup_;             // 所属窗口持有的音量浮层
  float reveal_ = 0.0f;                         // 滑入与淡入进度
  std::uint64_t last_position_sync_us_ = 0;     // 上次采样播放进度的时间
  std::optional<std::uint32_t> repaint_ticker_; // 请求重绘的定时任务
  std::uint64_t repaint_interval_ms_ = 0;       // 当前定时任务的间隔，零表示没有定时任务
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的控件存活标记
};

PlayerBar::PlayerBar(Widget *parent) :
  Widget(parent), content_(new Widget(this)), track_(new TrackInfo(content_)),
  controls_(new PlaybackControls(content_)), actions_(new PlayerActions(content_)),
  volume_popup_(new VolumeSliderPopup()) {
  constexpr float kSidePadding = 34.0f;
  constexpr float kSidePreferredWidth = 48.0f;
  // 两侧拥有相同的伸缩起点，中央播放键随窗口中线移动。
  track_->set_preferred_width(kSidePreferredWidth);
  actions_->set_preferred_width(kSidePreferredWidth);
  track_->set_margin(Insets::from_left(kSidePadding));
  actions_->set_margin(Insets::from_right(kSidePadding));
  content_->set_layout(new HBoxLayout);
  set_fixed_height(86.0f);
  set_visible(false);

  // 音量浮层盖在整棵控件树之上，由窗口持有
  window().add_overlay(volume_popup_);

  // 连接信号
  forwarded_signal(controls_->previous_clicked, previous_clicked);
  forwarded_signal(controls_->next_clicked, next_clicked);
  forwarded_signal(controls_->playback_mode_changed, playback_mode_changed);
  forwarded_signal(actions_->lyrics_clicked, lyrics_clicked);
  connect<&PlayerBar::toggle_volume_popup>(controls_->volume_clicked);
  connect<&PlayerBar::on_song_changed>(player::bass24_player().song_changed);
  connect<&PlayerBar::on_state_changed>(player::bass24_player().state_changed);
  sync_repaint_ticker();
}

PlayerBar::~PlayerBar() {
  stop_repaint_ticker();
  animation_manager->cancel(this);
}

void PlayerBar::set_lyrics_active(const bool active) const {
  actions_->set_lyrics_active(active);
}

void PlayerBar::dismiss_volume_popup_at(const float x, const float y) const {
  if (!volume_popup_->visible() || volume_popup_->contains(x, y)) {
    return;
  }
  const auto origin = window_position();
  const auto button =
    controls_->volume_button_bounds().make_offset(origin.x, origin.y + content_->y());
  if (!button.contains(x, y)) {
    volume_popup_->set_visible(false);
    controls_->set_volume_popup_open(false);
  }
}

void PlayerBar::paint(Canvas *canvas) {
  constexpr float kRadius = 15.0f;
  const auto offset = content_->y();
  const auto panel = local_bounds().make_inset(14.0f, 6.0f).make_offset(0.0f, offset);
  if (panel.is_empty()) return;

  draw_shadow(
    canvas,
    panel.make_offset(0.0f, 7.0f).make_inset(7.0f, 7.0f),
    kRadius,
    12.0f,
    from_argb(24, 25, 36, 52)
  );
  canvas->draw_rect(
    Rect::make_xywh(0.0f, offset, width(), 1.0f), PaintDesc { .color = from_argb(52, 42, 52, 68) }
  );
  canvas->draw_round_rect(
    panel, kRadius, kRadius, PaintDesc { .color = from_argb(186, 255, 255, 255) }
  );

  const auto glow =
    Rect::make_xywh(panel.left + 1.0f, panel.top + 1.0f, panel.width() - 2.0f, 24.0f);
  canvas->draw_round_rect(
    glow, kRadius - 2.0f, kRadius - 2.0f, PaintDesc { .color = from_argb(50, 255, 255, 255) }
  );
  canvas->draw_round_rect(
    panel.make_inset(0.5f, 0.5f),
    kRadius,
    kRadius,
    PaintDesc {
      .color = from_argb(126, 255, 255, 255),
      .stroke_width = 1.0f,
      .style = PaintStyle::Stroke,
    }
  );
}

void PlayerBar::render(Canvas *canvas) {
  sync_playback_position();
  if (reveal_ < 1.0f) {
    canvas->save_layer_alpha(reveal_);
  }
  Widget::render(canvas);
  if (reveal_ < 1.0f) {
    canvas->restore();
  }
}

void PlayerBar::layout_children() {
  content_->set_geometry(0.0f, slide_offset(), width(), height());
  Widget::layout_children();
  if (volume_popup_->visible()) {
    position_volume_popup();
  }
}

void PlayerBar::on_song_changed(const std::shared_ptr<const SongInfo> &song) {
  if (!song) return;
  track_->set_song(*song);
  controls_->reset_progress(song->duration_text());
  if (!visible()) {
    set_visible(true);
    start_animation<&PlayerBar::set_reveal>(reveal_, 1.0f, 350.0f, CubicBezier::EaseOut());
  }
}

void PlayerBar::on_state_changed(const player::PlaybackState state) {
  using player::PlaybackState;
  controls_->set_loading(state == PlaybackState::loading);
  controls_->set_playing(state == PlaybackState::playing);
  if (state == PlaybackState::playing) {
    last_position_sync_us_ = 0;
    controls_->set_duration(player::bass24_player().duration());
  } else if (state == PlaybackState::stopped) {
    controls_->set_position(0.0);
  }
  sync_repaint_ticker();
}

void PlayerBar::sync_playback_position() {
  const auto &audio = player::bass24_player();
  if (audio.state() != player::PlaybackState::playing) return;

  const auto now = profiling::frame_clock.now;
  if (last_position_sync_us_ == 0 || now - last_position_sync_us_ >= kPositionSyncIntervalUs) {
    last_position_sync_us_ = now;
    controls_->set_position(audio.position());
  }
}

void PlayerBar::sync_repaint_ticker() {
  using player::PlaybackState;
  const auto state = player::bass24_player().state();
  const std::uint64_t interval =
    state == PlaybackState::loading ? kLoadingFrameMs :
    state == PlaybackState::playing ? kPlayingFrameMs :
                                      0;
  if (interval == 0) {
    stop_repaint_ticker();
    return;
  }
  if (repaint_interval_ms_ == interval) return;

  stop_repaint_ticker();
  repaint_interval_ms_ = interval;
  // 定时任务在后台线程触发，回到 UI 线程后才能访问控件
  repaint_ticker_ = timer::interval(interval, [this, lifetime = std::weak_ptr(lifetime_)] {
    ui::dispatcher.post([this, lifetime] {
      if (!lifetime.expired()) {
        request_repaint();
      }
    });
  });
}

void PlayerBar::stop_repaint_ticker() {
  if (repaint_ticker_) {
    timer::cancel(*repaint_ticker_);
    repaint_ticker_.reset();
  }
  repaint_interval_ms_ = 0;
}

void PlayerBar::toggle_volume_popup() const {
  const bool open = !volume_popup_->visible();
  if (open) position_volume_popup();
  volume_popup_->set_visible(open);
  controls_->set_volume_popup_open(open);
}

void PlayerBar::position_volume_popup() const {
  constexpr float kPopupOverlap = 14.0f;                         // 浮层与播放栏的重叠距离
  constexpr float kWidth = VolumeSliderPopup::kPreferredWidth;   // 浮层宽度
  constexpr float kHeight = VolumeSliderPopup::kPreferredHeight; // 浮层高度
  const auto origin = window_position();
  const auto button = controls_->volume_button_bounds();
  const float x = std::round(origin.x + button.left + (button.width() - kWidth) * 0.5f);
  const float y = std::round(origin.y - kHeight + kPopupOverlap);
  // 覆盖层的坐标与窗口内容区相同，位置由窗口在排列覆盖层时应用
  volume_popup_->set_geometry(x, y, kWidth, kHeight);
}

Point PlayerBar::window_position() const noexcept {
  return Point::make(x() + parent_->x(), y() + parent_->y());
}

float PlayerBar::slide_offset() const noexcept {
  return std::round((1.0f - reveal_) * height());
}

void PlayerBar::set_reveal(const float reveal) noexcept {
  reveal_ = reveal;
  content_->set_y(slide_offset());
}

} // namespace components
