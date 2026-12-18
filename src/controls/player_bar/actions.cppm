export module components:player_bar_actions;

import std;
import player;
import yuri.graphics;
import yuri.ui;
import yuri.core;
import :player_bar_style;

using namespace yuri;

using namespace graphics;
using namespace ui::layout;
using ui::Widget;
using namespace ui::components;
namespace dsl = ui::dsl;

namespace controls::player_bar {

/** 按实际音质显示不同颜色的标签。 */
class QualityBadge : public Border {
public:
  /**
   * 创建音质标签。
   * @param parent 父控件
   */
  explicit QualityBadge(Widget *parent);

  static constexpr float kWidth = 46.f; // 音质标签宽度

  /**
   * 同步标签文字、配色和视觉基线。
   * @param quality 当前播放流音质
   */
  void set_quality(player::AudioQuality quality);

private:
  /**
   * 同步主题下的文字、底色和描边。
   * @param theme 当前主题
   */
  void update_style(const ui::theme::Theme &theme);

  Label *label_;                                                 // 音质文字
  player::AudioQuality quality_ = player::AudioQuality::unknown; // 音质档位
};

/** 可在播放器栏切换选中状态的歌词按钮。 */
class LyricsButton : public Button {
public:
  /**
   * 创建歌词按钮。
   * @param parent 父控件
   */
  explicit LyricsButton(Widget *parent);

  static constexpr float kSize = 40.f; // 歌词按钮边长

  /** 缩小悬停底色，保留整个按钮的点击区域。 */
  void layout_children() override;

  /**
   * 更新选中状态和按钮样式。
   * @param active 桌面歌词是否显示
   */
  void set_active(bool active);

private:
  /** 根据当前选中状态应用样式。 */
  void update_style();

  bool selected_ = false; // 是否选中歌词按钮
};

} // namespace controls::player_bar

export namespace controls::player_bar {

/** 播放栏右侧的附加操作。 */
class PlayerActions : public Widget {
public:
  /**
   * 创建靠右对齐的操作区域。
   * @param parent 父控件
   */
  explicit PlayerActions(Widget *parent);

  Signal<> lyrics_clicked; // 桌面歌词开关点击

  /**
   * 同步桌面歌词开关的选中状态。
   * @param active 桌面歌词是否显示
   */
  void set_lyrics_active(bool active) const;

  /**
   * 显示当前播放流的音质。
   * @param quality 音质档位
   */
  void set_quality(player::AudioQuality quality);

  /** 窄窗下将音质标签移到歌词按钮下方。 */
  void layout_children() override;

private:
  static constexpr float kSpacing = 10.f;      // 标签与歌词的间距
  LyricsButton *lyrics_;                       // 歌词按钮
  ui::Property<bool> narrow_;                  // 操作区宽度不足时换行
  ui::Property<player::AudioQuality> quality_; // 当前播放流音质
};

} // namespace controls::player_bar

using namespace controls::player_bar;

QualityBadge::QualityBadge(Widget *parent) : Border(parent) {
  dsl::Label("").size(12.f).content_align(Alignment::Center).ref(label_).take()(*this);
  connect<&QualityBadge::update_style>(ui::theme::theme_changed());
}

void QualityBadge::set_quality(const player::AudioQuality quality) {
  using player::AudioQuality;
  quality_ = quality;
  switch (quality) {
    case AudioQuality::lossless: label_->set_text("SQ"); break;
    case AudioQuality::high: label_->set_text("HQ"); break;
    default:
    case AudioQuality::standard: label_->set_text("标准"); break;
  }

  update_style(ui::theme::theme());
}

void QualityBadge::update_style(const ui::theme::Theme &theme) {
  using player::AudioQuality;
  const auto &palette = theme.colors;
  const bool lossless = quality_ == AudioQuality::lossless;
  const bool latin = lossless || quality_ == AudioQuality::high;
  const auto tint = latin ? (lossless ? palette.warning : palette.chart_line) : palette.text_body;
  label_->set_color(lerp_premul(tint, palette.text_title, .46f));
  set_border(with_alpha(tint, latin ? 160 : 100), 1.f);
  // 按大写字母主体居中，向下补偿 2px，给 Q 的尾部保留余量。
  set_style(
    {
      .background = with_alpha(tint, latin ? 32 : 18),
      .radius = 6.f,
      .padding = Insets::from_top(latin ? 4.f : 0.f),
    }
  );
}

LyricsButton::LyricsButton(Widget *parent) : Button("词", parent) {
  set_cursor(ui::CursorShape::Hand);
  set_min_width(0.f);
  set_min_height(0.f);
  set_preferred_width(kSize);
  set_fixed_height(kSize);
  set_vertical_alignment(VerticalAlignment::Center);
  render_text_.set_font(font::bold_font());
  update_style();
}

void LyricsButton::layout_children() {
  Button::layout_children();
  render_bg_.update(action_background(local_bounds()));
}

void LyricsButton::set_active(const bool active) {
  if (selected_ == active) return;
  selected_ = active;
  update_style();
}

void LyricsButton::update_style() {
  set_style_override([selected = selected_](ButtonStyles &styles, const ui::theme::Theme &theme) {
    const auto &palette = theme.colors;
    styles =
      player_button_styles(palette, false, selected ? palette.accent : palette.text_body, 20.f);
  });
}

PlayerActions::PlayerActions(Widget *parent) : Widget(parent) {
  const auto badge = [this]() -> dsl::ComponentNode<QualityBadge> {
    return dsl::Component<QualityBadge>()
      .fixed_size(QualityBadge::kWidth, 23.f)
      .property<&QualityBadge::set_quality>(quality_);
  };
  dsl::VBox(Alignment::Center)(
    dsl::HBox(Alignment::Center)
      .halignment(HorizontalAlignment::Right)
      .min_width(QualityBadge::kWidth)
      .height(LyricsButton::kSize)
      .spacing(kSpacing)(
        badge().vcenter().visible(!narrow_),
        dsl::Component<LyricsButton>().ref(lyrics_).on<&LyricsButton::clicked>([this] {
          lyrics_clicked.emit();
        })
      ),
    badge().halignment(HorizontalAlignment::Right).visible(narrow_)
  )
    .mount(this);
}

void PlayerActions::set_lyrics_active(const bool active) const {
  lyrics_->set_active(active);
}

void PlayerActions::set_quality(const player::AudioQuality quality) {
  quality_ = quality;
}

void PlayerActions::layout_children() {
  narrow_ = width() < QualityBadge::kWidth + kSpacing + LyricsButton::kSize;
  lyrics_->set_visible(ui::supports_multiple_windows() && width() >= LyricsButton::kSize);
  Widget::layout_children();
}
