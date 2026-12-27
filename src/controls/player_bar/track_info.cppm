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
constexpr float kLabelWidthWithCover = 48.f; // 显示封面时为曲名预留的宽度
constexpr float kCoverSize = 52.f;           // 封面边长
constexpr float kCoverRadius = 9.f;          // 封面圆角半径

/** 专辑封面按钮，暂无封面时仍可从音符进入详情。 */
class CoverButton final : public Button {
public:
  /**
   * 创建封面按钮。
   * @param parent 所属歌曲信息区
   */
  explicit CoverButton(Widget *parent);

  ui::Property<ImagePtr> image; // 与详情页共用的专辑封面

  /**
   * 绘制封面和悬停时的展开图标。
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

  Signal<> cover_clicked; // 点击专辑封面

  /** 获取可订阅的专辑封面。 */
  [[nodiscard]] ui::Property<ImagePtr> &cover_image() const {
    return cover_->image;
  }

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

  CoverButton *cover_;    // 封面按钮
  Widget *labels_;        // 曲名和歌手所在的列
  Label *title_;          // 曲名
  Label *artist_;         // 歌手
  std::string album_mid_; // 当前专辑
};

} // namespace controls::player_bar

using namespace controls::player_bar;

/**
 * 缺少封面时绘制音符。
 * @param canvas 封面画布
 */
void draw_cover_note(Canvas *canvas) {
  const auto &palette = ui::theme::theme().colors;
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

CoverButton::CoverButton(Widget *parent) : Button("", parent) {
  set_cursor(ui::CursorShape::Hand);
  set_min_width(0.f);
  bind(image, [this](const ImagePtr &) {
    request_repaint();
  });
}

void CoverButton::paint(Canvas *canvas) {
  canvas->clip_rrect(RRect::make_rect_xy(local_bounds(), kCoverRadius, kCoverRadius));
  if (image.get()) {
    canvas->draw_image_rect(image.get(), local_bounds());
  } else {
    canvas->draw_rect(
      local_bounds(), PaintDesc { .color = ui::theme::theme().colors.avatar_surface }
    );
    draw_cover_note(canvas);
  }
  if (!is_hovered()) return;
  canvas->draw_rect(
    local_bounds(), PaintDesc { .color = is_pressed() ? 0x99000000u : 0x66000000u }
  );
  const Paint stroke = PaintDesc { .color = colors::white, .stroke_width = 2.f };
  canvas->translate(width() * .5f, height() * .5f);
  const float edge = is_pressed() ? 8.f : 10.f;
  for (int corner = 0; corner < 4; ++corner) {
    canvas->draw_line(edge - 6.f, edge, edge, edge, stroke);
    canvas->draw_line(edge, edge, edge, edge - 6.f, stroke);
    canvas->rotate(90.f);
  }
}

TrackInfo::TrackInfo(Widget *parent) : Widget(parent) {
  dsl::HBox(kTrackInfoSpacing)(
    dsl::Component<CoverButton>().fixed_size(kCoverSize, kCoverSize).vcenter().ref(cover_),
    dsl::VBox(Alignment::Center)
      .ref(labels_)
      .margin(Insets::from_right(4.f))
      .width(0.f)
      .spacing(5.f)(
        dsl::Label("").height(20.f).content_align(Alignment::CenterLeft).ref(title_),
        dsl::Label("").height(17.f).content_align(Alignment::CenterLeft).ref(artist_)
      )
  )
    .mount(this);
  forwarded_signal(cover_->clicked, cover_clicked);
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
  cover_->image = nullptr;
  if (!album_mid_.empty()) load_cover(album_mid_);
}

void TrackInfo::layout_children() {
  // 窄窗口优先保留详情入口。
  cover_->set_visible(width() >= kCoverSize);
  labels_->set_visible(
    !cover_->visible() || width() >= kCoverSize + kTrackInfoSpacing + kLabelWidthWithCover
  );
  Widget::layout_children();
}

ui::runtime::DetachedTask TrackInfo::load_cover(const std::string mid) {
  auto image =
    graphics::Image::from_encoded(co_await qqmusic_api::album::get_album_cover(500, mid));
  if (!image) co_return;
  co_await ui::runtime::ui_thread();
  if (album_mid_ == mid) cover_->image = std::move(image);
}
