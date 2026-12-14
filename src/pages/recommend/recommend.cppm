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
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>();       // 延迟任务使用的页面存活标记

  /**
   * 初始化页面布局。
   */
  void setup_ui();

  /** 在后台取每日推荐歌曲，控件只在 UI 线程创建。 */
  void load_songs();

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
  void load_cover(Image *image, std::string album_mid);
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

void RecommendPage::load_songs() {
  // 网络请求在后台线程完成，歌曲行和它们的子控件只在 UI 线程创建
  thread_manager->addTask([this, lifetime = std::weak_ptr(lifetime_)] {
    auto songs = get_daily_recommend().songs;
    ui::dispatcher.post([this, lifetime, songs = std::move(songs)]() mutable {
      if (!lifetime.expired()) {
        show_songs(songs);
      }
    });
  });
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

void RecommendPage::load_cover(Image *image, std::string album_mid) {
  thread_manager->addTask(
    [image, album_mid = std::move(album_mid), lifetime = std::weak_ptr(lifetime_)] {
      const auto image_url = qqmusic_api::album::get_album_cover(300, album_mid);
      const auto image_data = curl::get(image_url);
      // 图片在后台解码；控件只在 UI 线程访问，页面销毁后迟到的封面直接丢弃
      if (!image_data || lifetime.expired()) return;
      auto picture = graphics::Image::from_encoded(*image_data);
      ui::dispatcher.post([image, lifetime, picture = std::move(picture)]() mutable {
        if (!lifetime.expired()) {
          image->set_image(std::move(picture));
        }
      });
    }
  );
}

} // namespace pages
