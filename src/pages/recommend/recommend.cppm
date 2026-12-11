//
// Created by yuri on 2026/11/28.
//

export module pages:recommend;

import yuri.ui;
import yuri.core;
import qq_music_api;
import std;

using ui::Widget;
using namespace ui::components;
using namespace ui::layout;

namespace pages {

export class RecommendPage : public Border {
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
};

RecommendPage::RecommendPage(Widget *parent) : Border(parent) {
  setup_ui();
}

Widget *create_song_item(const SonglistType &song, ScrollArea *song_list) {
  return nullptr;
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
  thread_manager->addTask([this] {
    using namespace qqmusic_api::radio;
    const auto result = get_daily_recommend();
    auto index = 0;
    for (const auto &data = result.songs; const auto &song : data) {
      yuri::info("推荐歌曲 -> {}, mid: {}", song.name, song.mid);
      index++;
      auto widget = new Widget(song_list_);
      widget->set_layout(new HBoxLayout());

      // index
      const auto label = new Label(std::to_string(index), widget);
      label->set_font_size(18);
      label->set_preferred_width(20);
      label->set_margin({ 8, 0 });
      label->set_horizontal_alignment(HorizontalAlignment::Left);
      label->set_context_alignment(Alignment::Center);

      // cover
      auto image = new Image(widget);
      image->set_preferred_size(50, 50);
      image->set_horizontal_alignment(HorizontalAlignment::Left);
      image->set_margin({ 8, 0 });
      image->set_radius(6);

      thread_manager->addTask([mid = song.album.mid, image] {
        const auto image_url = qqmusic_api::album::get_album_cover(300, mid);
        const auto image_data = curl::get(image_url).value();
        image->load_from_data(image_data.data(), image_data.size());
      });

      // button
      new Button(song.name, widget);
    }
  });
}

} // namespace pages
