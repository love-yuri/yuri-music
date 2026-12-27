export module components:player_bar;

import std;
import models;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :player_bar_actions;
import :player_bar_playback_controls;
import :player_bar_track_info;

using namespace yuri;
using namespace controls::player_bar;
using namespace ui;
using namespace ui::layout;

constexpr std::uint64_t kPlayingFrameMs = 100; // 播放进度的采样周期（毫秒）

export namespace components {

/** 组合左侧歌曲信息、中间播放控件和右侧附加操作。 */
class PlayerBar : public Widget {
public:
  /**
   * 创建播放栏并同步播放状态。
   * @param parent 父控件
   */
  explicit PlayerBar(Widget *parent);

  /** 停止重绘驱动任务并断开播放器订阅。 */
  ~PlayerBar() override;

  Signal<> previous_clicked; // 上一首
  Signal<> next_clicked;     // 下一首
  Signal<> lyrics_clicked;   // 桌面歌词开关点击
  Signal<> cover_clicked;    // 专辑封面点击

  /** 共享当前歌曲的封面，避免详情页重复请求和解码。 */
  [[nodiscard]] Property<ImagePtr> &cover_image() const {
    return track_->cover_image();
  }

  /**
   * 同步桌面歌词开关的选中状态。
   * @param active 桌面歌词是否显示
   */
  void set_lyrics_active(bool active) const;

  /**
   * 进入详情页后退出布局并停用进度轮询，仍接收选曲和封面。
   * @param active 是否处于详情页
   */
  void set_detail_active(bool active);

  /** 更新播放栏子控件的位置。 */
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
   * 播放时定时采样位置，仅在进度发生变化时请求重绘。
   */
  void sync_repaint_ticker();

  /** 停止重绘驱动任务，已交给线程池的最后一次触发由存活标记挡下。 */
  void stop_repaint_ticker();

  TrackInfo *track_;                                          // 左侧歌曲信息
  Widget *center_;                                            // 中间播放和进度区域
  PlaybackControls *controls_;                                // 中间播放控件
  ProgressRow *progress_;                                     // 播放进度和时长
  PlayerActions *actions_;                                    // 右侧桌面歌词等附加操作
  std::optional<std::uint32_t> repaint_ticker_;               // 请求重绘的定时任务
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的控件存活标记
};

PlayerBar::PlayerBar(Widget *parent) : Widget(parent) {
  set_fixed_height(90.f);
  set_visible(false);

  // 两边从相同的宽度开始伸缩，曲名和音质变化不影响播放键的位置。
  Border *surface = nullptr;
  Divider *line = nullptr;
  dsl::VBox()(
    dsl::Divider().thickness(1.f).flex(0.f).ref(line),
    dsl::Border().ref(surface)(dsl::HBox().padding(Insets(8.f, 0.f, 8.f, 1.f))(
      dsl::Component<TrackInfo>().width(0.f).ref(track_),
      dsl::VBox(Alignment::Center)
        .flex(0.f)
        .ref(center_)(
          dsl::Component<PlaybackControls>().height(44.f).hcenter().ref(controls_),
          dsl::Component<ProgressRow>().height(28.f).ref(progress_)
        ),
      dsl::Component<PlayerActions>().width(0.f).ref(actions_)
    ))
  )
    .mount(this);

  surface->set_style_override([line](CardStyle &style, const ui::theme::Theme &theme) {
    style = { .background = theme.colors.surface_solid };
    line->set_color(theme.colors.border);
  });

  // 连接信号
  forwarded_signal(controls_->previous_clicked, previous_clicked);
  forwarded_signal(controls_->next_clicked, next_clicked);
  forwarded_signal(actions_->lyrics_clicked, lyrics_clicked);
  forwarded_signal(track_->cover_clicked, cover_clicked);
  auto &audio = player::bass24_player();
  connect<&PlayerBar::on_song_changed>(audio.song_changed);
  connect<&PlayerBar::on_state_changed>(audio.state_changed);
  connect<&PlayerBar::sync_playback_position>(audio.seeked);
  on_song_changed(audio.current_song());
  on_state_changed(audio.state());
}

PlayerBar::~PlayerBar() {
  stop_repaint_ticker();
}

void PlayerBar::set_lyrics_active(const bool active) const {
  actions_->set_lyrics_active(active);
}

void PlayerBar::set_detail_active(const bool active) {
  set_collapsed(active);
  if (!active) {
    controls_->update_mode_button();
    sync_playback_position();
  }
  sync_repaint_ticker();
}

void PlayerBar::layout_children() {
  // 仅中栏分为上下两行，封面、文字组和右侧操作始终相对整栏居中。
  const float inset = std::clamp(std::round(width() * 0.025f) - 8.f, 0.f, 20.f);
  track_->set_margin(Insets::from_left(inset));
  actions_->set_margin(Insets::from_right(inset));
  // 中等宽度下先缩短进度条，给两侧各保留封面、曲名和边距所需的空间。
  constexpr float kSideWidth = 196.f; // 包含外边距的单侧目标宽度
  const float middle = std::clamp(width() - 2.f * kSideWidth, width() * .36f, width() * .48f);
  center_->set_preferred_width(std::clamp(std::round(middle), 160.f, 648.f));
  Widget::layout_children();
}

void PlayerBar::on_song_changed(const std::shared_ptr<const SongInfo> &song) {
  if (!song) return;
  track_->set_song(*song);
  progress_->set_duration(song->duration);
  progress_->set_position(0.0);
  set_visible(true);
}

void PlayerBar::on_state_changed(const player::PlaybackState state) {
  using player::PlaybackState;
  controls_->set_state(state);
  actions_->set_quality(player::bass24_player().quality());
  if (state == PlaybackState::fetching) {
    // 远端歌曲还没有标题和封面，先给出切歌反馈。
    track_->set_song(SongInfo { .title = "正在加载歌曲…" });
    progress_->set_duration(0);
    progress_->set_position(0);
    set_visible(true);
  } else if (state == PlaybackState::playing) {
    progress_->set_duration(player::bass24_player().duration());
    sync_playback_position();
  } else if (state == PlaybackState::stopped) {
    // 取歌失败或被取消时恢复原曲，移除等待提示。
    const auto song = player::bass24_player().current_song();
    if (song)
      on_song_changed(song);
    else
      set_visible(false);
  } else if (state == PlaybackState::loading) {
    progress_->set_position(0.0);
  }
  sync_repaint_ticker();
}

void PlayerBar::sync_playback_position() {
  const auto &audio = player::bass24_player();
  const auto state = audio.state();
  if (state != player::PlaybackState::playing && state != player::PlaybackState::paused) return;

  progress_->set_position(audio.position());
}

void PlayerBar::sync_repaint_ticker() {
  if (!visible() || player::bass24_player().state() != player::PlaybackState::playing) {
    stop_repaint_ticker();
    return;
  }
  if (repaint_ticker_) return;
  // 定时任务在后台线程触发，回到 UI 线程后才能访问控件
  repaint_ticker_ = timer::interval(kPlayingFrameMs, [this, lifetime = std::weak_ptr(lifetime_)] {
    ui::dispatcher.post([this, lifetime] {
      if (!lifetime.expired()) {
        sync_playback_position();
      }
    });
  });
}

void PlayerBar::stop_repaint_ticker() {
  if (repaint_ticker_) {
    timer::cancel(*repaint_ticker_);
    repaint_ticker_.reset();
  }
}

} // namespace components
