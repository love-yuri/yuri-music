export module components:player_bar_track_info;

import std;
import models;
import qq_music_api;
import yuri.core;
import yuri.graphics;
import yuri.ui;

using namespace yuri;

using namespace graphics;
namespace dsl = ui::dsl;
using namespace ui::layout;
using ui::Widget;
using namespace ui::components;
using ui::render::PaintDesc;

namespace controls::player_bar {

constexpr float kTrackInfoSpacing = 10.0f;   // 封面与文字的间距
constexpr float kLabelWidthWithCover = 80.f; // 显示封面时为曲名预留的宽度
constexpr float kCoverSize = 52.f;           // 封面边长
constexpr float kCoverRadius = 9.f;          // 封面圆角半径

/** 暂无专辑封面时显示的音符。 */
class CoverPlaceholder : public Widget {
public:
  using Widget::Widget;

  /**
   * 绘制圆角底色与音符。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;
};

} // namespace controls::player_bar

export namespace controls::player_bar {

/** 播放栏左侧的专辑封面和歌曲信息。 */
class TrackInfo : public Widget, public ui::runtime::AsyncLifetime {
public:
  /**
   * 创建歌曲信息区。
   * @param parent 父控件
   */
  explicit TrackInfo(Widget *parent);

  /**
   * 更新歌曲信息。
   * @param song 当前歌曲
   */
  void set_song(const SongInfo &song);

  /** 根据可用空间显示封面和文字。 */
  void layout_children() override;

private:
  /**
   * 加载专辑封面并丢弃切歌后迟到的结果。
   * @param mid 请求时的专辑标识
   */
  ui::runtime::DetachedTask load_cover(std::string mid);

  Widget *cover_;                // 封面区域
  Label *title_;                 // 曲名
  Label *artist_;                // 歌手
  std::string album_mid_;        // 当前专辑
  ui::Property<ImagePtr> image_; // 封面图片
};

} // namespace controls::player_bar

using namespace controls::player_bar;

void CoverPlaceholder::paint(Canvas *canvas) {
  const auto &palette = ui::theme::theme().colors;
  canvas->draw_round_rect(
    local_bounds(), kCoverRadius, kCoverRadius, PaintDesc { .color = palette.avatar_surface }
  );
  const Paint fill = PaintDesc { .color = palette.text_body };
  static const auto note =
    PathBuilder()
      .move_to(19, 17)
      .line_to(36, 13)
      .line_to(36, 31)
      .line_to(33.5f, 31)
      .line_to(33.5f, 19)
      .line_to(21.5f, 22)
      .line_to(21.5f, 34)
      .line_to(19, 34)
      .close()
      .detach();
  canvas->draw_path(note, fill);
  canvas->draw_circle(17.5f, 34, 4, fill);
  canvas->draw_circle(32, 31, 4, fill);
}

TrackInfo::TrackInfo(Widget *parent) : Widget(parent) {
  const auto loaded = image_.map([](const ImagePtr &image) {
    return static_cast<bool>(image);
  });
  dsl::HBox(kTrackInfoSpacing)(
    dsl::HBox()
      .fixed_size(kCoverSize, kCoverSize)
      .vcenter()
      .ref(cover_)(
        dsl::Image().radius(kCoverRadius).source(image_).visible(loaded),
        dsl::Component<CoverPlaceholder>().visible(!loaded)
      ),
    dsl::VBox(Alignment::Center)
      .margin(Insets::from_right(4.f))
      .width(0.f)
      .spacing(5.f)(
        dsl::Label("").height(20.f).content_align(Alignment::CenterLeft).ref(title_),
        dsl::Label("").height(17.f).content_align(Alignment::CenterLeft).ref(artist_)
      )
  )
    .mount(this);
  title_->set_style_override([](LabelStyle &style, const ui::theme::Theme &theme) {
    style = { theme.metrics.font_body + 1.f, theme.colors.text_title };
  });
  artist_->set_style_override([](LabelStyle &style, const ui::theme::Theme &theme) {
    style = { theme.metrics.font_caption, theme.colors.text_body };
  });
}

void TrackInfo::set_song(const SongInfo &song) {
  title_->set_text(song.title);
  artist_->set_text(song.artist);
  artist_->set_visible(!song.artist.empty());
  if (album_mid_ == song.album_mid) return;
  album_mid_ = song.album_mid;
  image_ = nullptr;
  if (!album_mid_.empty()) load_cover(album_mid_);
}

void TrackInfo::layout_children() {
  cover_->set_visible(width() >= kCoverSize + kTrackInfoSpacing + kLabelWidthWithCover);
  Widget::layout_children();
}

ui::runtime::DetachedTask TrackInfo::load_cover(const std::string mid) {
  auto image =
    graphics::Image::from_encoded(co_await qqmusic_api::album::get_album_cover(300, mid));
  if (!image) co_return;
  co_await ui::runtime::ui_thread();
  if (album_mid_ == mid) image_ = std::move(image);
}
