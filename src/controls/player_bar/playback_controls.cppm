export module components:player_bar_playback_controls;

import std;
import player;
import yuri.core;
import yuri.graphics;
import yuri.ui;
import :player_bar_slider;
import :player_bar_style;
import :player_bar_transport_button;
import :player_bar_volume_popup;

using namespace yuri;

using namespace graphics;
using namespace ui::layout;
using ui::Widget;
using namespace ui::components;
namespace dsl = ui::dsl;

namespace controls::player_bar {

/** 用水平布局组合时长标签与可拖动的进度条。 */
export class ProgressRow : public Widget {
public:
  /**
   * 创建进度行。
   * @param parent 父控件
   */
  explicit ProgressRow(Widget *parent);

  /**
   * 同步播放器报告的时长。
   * @param seconds 时长，单位为秒
   */
  void set_duration(double seconds);

  /**
   * 同步播放器报告的播放位置。
   * @param seconds 当前播放位置，单位为秒
   */
  void set_position(double seconds);

  /** 空间不足时优先保留可拖动的轨道和当前时间。 */
  void layout_children() override;

private:
  /**
   * 预览拖动位置的时间。
   * @param ratio 归一化播放位置
   */
  void preview(float ratio);

  /**
   * 更新已播放时间标签。
   * @param seconds 已播放秒数
   */
  void set_elapsed(int seconds);

  /**
   * 提交滑条操作并更新经过时间。
   * @param ratio 归一化播放位置
   */
  void seek(float ratio);

  Label *elapsed_;          // 已播放时间
  PlayerSlider *slider_;    // 播放进度滑条
  Label *total_;            // 总时长
  double duration_ = 0.0;   // 当前歌曲时长
  int elapsed_seconds_ = 0; // 最近显示的已播放秒数
};

/** 以播放键为中心，对称排列切歌、播放模式和音量按钮。 */
export class PlaybackControls : public Widget {
public:
  Signal<> previous_clicked; // 上一首
  Signal<> next_clicked;     // 下一首

  /**
   * 创建中央播放控件。
   * @param parent 父控件
   */
  explicit PlaybackControls(Widget *parent);

  /**
   * 根据播放状态同步主按钮的图标和可用状态。
   * @param state 播放器报告的状态
   */
  void set_state(player::PlaybackState state) const;

  /** 从播放详情返回时同步顺序或随机播放图标。 */
  void update_mode_button() const;

private:
  /**
   * 同步音量按钮的静音状态。
   * @param volume 归一化音量
   */
  void set_volume(float volume);

  /** 切换顺序和随机播放。 */
  void toggle_playback_mode() const;

  /** 更新音量按钮的图标与选中状态。 */
  void update_volume_button() const;

  TransportButton *mode_;          // 播放方式按钮
  TransportButton *volume_;        // 音量按钮
  TransportButton *play_;          // 播放主按钮
  bool muted_ = false;             // 是否静音
  ui::Property<bool> volume_open_; // 音量浮层打开状态
};

} // namespace controls::player_bar

using namespace controls::player_bar;

/**
 * 将整秒格式化为 m:ss。
 * @param seconds 总秒数
 * @return 时长文字
 */
std::string format_time(const int seconds) {
  return std::format("{}:{:02}", seconds / 60, seconds % 60);
}

ProgressRow::ProgressRow(Widget *parent) : Widget(parent) {
  dsl::HBox(4.f)(
    dsl::Label("0:00").width(42.f).flex(0.f).content_align(Alignment::CenterRight).ref(elapsed_),
    dsl::Component<PlayerSlider>(PlayerSlider::Mode::Seek)
      .ref(slider_)
      .on<&PlayerSlider::seek_preview, &ProgressRow::preview>(this)
      .on<&PlayerSlider::value_changed, &ProgressRow::seek>(this),
    dsl::Label("").width(42.f).flex(0.f).content_align(Alignment::CenterLeft).ref(total_)
  )
    .mount(this);
  style_caption(*elapsed_);
  style_caption(*total_);
}

void ProgressRow::layout_children() {
  total_->set_visible(width() >= 192.f);
  elapsed_->set_visible(width() >= 144.f);
  Widget::layout_children();
}

void ProgressRow::set_duration(const double seconds) {
  duration_ = seconds;
  total_->set_text(format_time(static_cast<int>(std::lround(seconds))));
}

void ProgressRow::set_position(const double seconds) {
  slider_->set_value(duration_ > 0.001 ? static_cast<float>(seconds / duration_) : 0.0f);
  if (!slider_->is_pressed()) set_elapsed(static_cast<int>(seconds));
}

void ProgressRow::preview(const float ratio) {
  set_elapsed(static_cast<int>(duration_ * ratio));
}

void ProgressRow::set_elapsed(const int whole_seconds) {
  if (whole_seconds == elapsed_seconds_) return;

  elapsed_seconds_ = whole_seconds;
  elapsed_->set_text(format_time(whole_seconds));
}

void ProgressRow::seek(const float ratio) {
  auto &audio = player::bass24_player();
  // 无法跳转时也以真实播放位置结束预览。
  audio.seek(audio.duration() * ratio);
  set_position(audio.position());
}

PlaybackControls::PlaybackControls(Widget *parent) : Widget(parent) {
  dsl::HBox(Alignment::Center)
    .spacing(4.f)(
      dsl::Component<TransportButton>(TransportIcon::Repeat, false)
        .width(48.f)
        .ref(mode_)
        .on<&TransportButton::clicked, &PlaybackControls::toggle_playback_mode>(this),
      dsl::Component<TransportButton>(TransportIcon::Previous, false)
        .width(48.f)
        .on<&TransportButton::clicked>([this] {
          previous_clicked.emit();
        }),
      dsl::Component<TransportButton>(TransportIcon::Play, true)
        .fixed_size(40.f, 40.f)
        .ref(play_)
        .on<&TransportButton::clicked, &player::AudioPlayer::toggle>(&player::bass24_player()),
      dsl::Component<TransportButton>(TransportIcon::Next, false)
        .width(48.f)
        .on<&TransportButton::clicked>([this] {
          next_clicked.emit();
        }),
      dsl::Component<TransportButton>(TransportIcon::Volume, false)
        .width(48.f)
        .ref(volume_)
        .on<&TransportButton::clicked>([this] {
          volume_open_ = !volume_open_.get();
        })
        .popup(
          dsl::Popup(volume_open_)
            .placement(ui::Placement::Top)
            .gap(8.f)
            .dismiss_on_outside_press()
            .dismiss_on_escape()
            .dismiss_on_focus_lost()
            .content(dsl::Component<components::VolumeSliderPopup>())
        )
    )
    .mount(this);

  auto &audio = player::bass24_player();
  connect<&PlaybackControls::set_volume>(audio.volume_changed);
  events().append(volume_open_.bind([this](const bool) {
    update_volume_button();
  }));
  set_volume(audio.volume());
  update_mode_button();
}

void PlaybackControls::set_state(const player::PlaybackState state) const {
  using player::PlaybackState;
  const auto icon = state == PlaybackState::playing ? TransportIcon::Pause : TransportIcon::Play;
  const bool loading = state == PlaybackState::fetching || state == PlaybackState::loading;
  play_->set_icon(loading ? TransportIcon::Loading : icon);
}

void PlaybackControls::set_volume(const float volume) {
  muted_ = volume <= 0.001f;
  update_volume_button();
}

void PlaybackControls::toggle_playback_mode() const {
  auto &playlist = player::playlist_player();
  playlist.set_random(!playlist.random());
  update_mode_button();
}

void PlaybackControls::update_mode_button() const {
  const bool random = player::playlist_player().random();
  mode_->set_icon(random ? TransportIcon::Shuffle : TransportIcon::Repeat, random);
}

void PlaybackControls::update_volume_button() const {
  volume_->set_icon(muted_ ? TransportIcon::Muted : TransportIcon::Volume, volume_open_.get());
}
