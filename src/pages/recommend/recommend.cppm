//
// Created by yuri on 2026/11/28.
//
export module pages:recommend;

import yuri.ui;
import yuri.core;
import yuri.graphics;
import qq_music_api;
import std;

using namespace yuri;

using ui::Widget;
using namespace ui::components;
using namespace ui::layout;
using namespace qqmusic_api::radio;

namespace pages {

export class RecommendPage : public Border, public ui::runtime::AsyncLifetime {
public:
  /**
   * 创建推荐页面。
   * @param parent 父控件
   */
  explicit RecommendPage(Widget *parent);

private:
  Widget *content_ = new Widget(this);                              // 承载布局的内容容器
  VBoxLayout *layout_ = new VBoxLayout(VerticalAlignment::Stretch); // 内容的垂直布局
  Label *title_ = new Label("推荐", content_);                      // 页面标题
  Label *subtitle_ = new Label("每日推荐", content_);               // 页面副标题
  ScrollArea *song_list_ = new ScrollArea(content_);                // 歌曲列表

  /**
   * 初始化页面布局。
   */
  void setup_ui();

  /** 在后台取每日推荐歌曲，控件只在 UI 线程创建。 */
  ui::runtime::DetachedTask load_songs();

  /**
   * 为每首推荐歌曲创建一行：序号、封面和歌名。
   * @param songs 每日推荐歌曲
   */
  void show_songs(const std::vector<SonglistType> &songs);

  /**
   * 在后台下载并解码专辑封面，回到 UI 线程后交给图片控件。
   * @param image 接收封面的图片控件
   * @param album_mid 专辑标识
   */
  ui::runtime::DetachedTask load_cover(Image *image, std::string album_mid);
};

RecommendPage::RecommendPage(Widget *parent) : Border(parent) {
  setup_ui();
}

void RecommendPage::setup_ui() {
  content_->set_layout(layout_);
  set_padding(10);

  // 标题
  title_->set_vertical_alignment(VerticalAlignment::Top);

  // 副标题
  subtitle_->set_font_size(36);
  subtitle_->set_vertical_alignment(VerticalAlignment::Top);

  // 列表
  song_list_->set_spacing(6);
  load_songs();
}

ui::runtime::DetachedTask RecommendPage::load_songs() {
  const auto result = co_await get_daily_recommend();
  co_await ui::runtime::ui_thread();
  show_songs(result.songs);
}

void RecommendPage::show_songs(const std::vector<SonglistType> &songs) {
  int index = 0;
  for (const auto &song : songs) {
    ++index;
    yuri::info("推荐歌曲 -> {}, mid: {}", song.name, song.mid);
    auto *const row = new Widget(song_list_);
    row->set_layout(new HBoxLayout());

    // index
    const auto label = new Label(std::to_string(index), row);
    label->set_font_size(18);
    label->set_preferred_width(20);
    label->set_margin({ 8, 0 });
    label->set_horizontal_alignment(HorizontalAlignment::Left);
    label->set_context_alignment(Alignment::Center);

    // cover
    auto *const image = new Image(row);
    image->set_preferred_size(50, 50);
    image->set_horizontal_alignment(HorizontalAlignment::Left);
    image->set_margin({ 8, 0 });
    image->set_radius(6);
    load_cover(image, song.album.mid);

    // button
    new Button(song.name, row);
  }
}

ui::runtime::DetachedTask RecommendPage::load_cover(Image *image, const std::string album_mid) {
  if (album_mid.empty()) co_return;
  auto picture =
    graphics::Image::from_encoded(co_await qqmusic_api::album::get_album_cover(300, album_mid));
  if (!picture) co_return;
  co_await ui::runtime::ui_thread();
  image->set_image(std::move(picture));
}

} // namespace pages
