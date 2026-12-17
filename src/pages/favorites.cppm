//
// Created by yuri on 2026/2/7.
//

export module pages:favorites;

import std;
import components;
import yuri.core;
import models;
import qq_music_api;
import yuri.graphics;
import store;
import yuri.ui;
import yuri.ui.dsl;
import player;

using namespace yuri;

using namespace components;
using namespace graphics;
using namespace ui::layout;
using namespace ui::render;
using namespace player;

constexpr std::string_view kFavoritesName = "我喜欢"; // “我喜欢”歌单的名称

export namespace pages {

class FavoritesPage : public ui::components::Border, public ui::runtime::AsyncLifetime {
public:
  /**
   * 创建我喜欢页面。
   * @param parent 父级控件
   */
  explicit FavoritesPage(Widget *parent = nullptr);

private:
  /**
   * 初始化ui
   */
  void setup_ui();

  /** 请求加载下一页歌曲。 */
  void load_more();

  /** 在后台查找“我喜欢”歌单。 */
  ui::runtime::DetachedTask find_playlist();

  /**
   * 将新加载的歌曲添加到列表。
   * @param songs 后台加载完成时的歌曲快照
   */
  void show_loaded_songs(std::span<const SongInfo> songs);

  /**
   * 处理歌曲行双击事件。
   * @param item 被双击的歌曲行
   */
  void on_song_double_clicked(const SongItem *item) const;

  /**
   * 根据应用级当前歌曲更新页面选中状态。
   * @param info 当前播放歌曲
   */
  void on_current_song_changed(const std::shared_ptr<const SongInfo> &info);

  std::shared_ptr<PlaylistSource> playlist_source_; // 页面展示的“我喜欢”歌单
  ui::Property<std::vector<SongInfo>> songs_;       // 已加载的全部歌曲
  ui::Property<std::string> current_song_mid_;      // 当前播放歌曲标识
  bool finding_playlist_ = false;                   // 是否正在查找歌单
};

FavoritesPage::FavoritesPage(Widget *parent) : Border(parent) {
  set_padding(Insets(28, 24, 34, 12));
  setup_ui();
}

void FavoritesPage::setup_ui() {
  using namespace ui::dsl;

  set_padding(Insets(28, 24, 34, 12));
  auto *const content = new Widget(this);

  VBox()
    .spacing(8.f)(
      Label("我喜欢")
        .size(30)
        .color(from_argb(255, 20, 26, 36))
        .content_align(Alignment::CenterLeft)
        .align(Alignment::TopLeft)
        .height(42),
      Label("双击歌曲开始播放，列表会在滚动到底部时继续加载")
        .size(12.5f)
        .color(from_argb(170, 56, 68, 86))
        .content_align(Alignment::CenterLeft)
        .align(Alignment::TopLeft)
        .height(24),
      LazyColumn(songs_)
        .item_height(68.f)
        .overscan(4)
        .key(&SongInfo::mid)
        .item([this](const SongInfo &song, const std::size_t index) {
          return Component<SongItem>(static_cast<int>(index), std::cref(song), false)
            .property<&SongItem::setSelected>(current_song_mid_ == song.mid)
            .on<&SongItem::doubleClicked, &FavoritesPage::on_song_double_clicked>(this)
            .context_menu(Menu(
              MenuItem("下一首播放").on_click([this, index] {
                const auto next = songs_.get().at(index);
                playlist_player().enqueue_next(next);
              }),
              MenuItem("评论")
            ));
        })
        .on_reach_end([this] {
          load_more();
        })
    )
    .mount(content);

  connect<&FavoritesPage::on_current_song_changed>(bass24_player().song_changed);
  on_current_song_changed(bass24_player().current_song());

  // 只有已登录才能取到“我喜欢”歌单
  bind(store::user_profile_store->logged_in, [this](const bool logged_in) {
    if (logged_in) {
      load_more();
    }
  });
}

void FavoritesPage::load_more() {
  if (playlist_source_) {
    playlist_source_->load_more();
  } else {
    find_playlist();
  }
}

ui::runtime::DetachedTask FavoritesPage::find_playlist() {
  if (finding_playlist_) co_return;
  finding_playlist_ = true;
  std::optional<PlayListInfo> info;
  const auto result = co_await qqmusic_api::playlist::get_user_playlists();
  for (const auto &value : result.data.disslist) {
    if (value.diss_name == kFavoritesName) {
      info = PlayListInfo::from_api(value);
      break;
    }
  }

  co_await ui::runtime::ui_thread();
  finding_playlist_ = false;
  if (!info) co_return;
  playlist_source_ = std::make_shared<PlaylistSource>(std::move(*info));

  // 此处应该判断属于哪个歌单的
  if (bass24_player().current_song()) {
    playlist_player().set_source(playlist_source_);
  }

  connect<&FavoritesPage::show_loaded_songs>(playlist_source_->songs_loaded);
  load_more();
}

void FavoritesPage::show_loaded_songs(const std::span<const SongInfo> songs) {
  if (songs.empty()) return;
  songs_.update([songs](auto &values) {
    values.append_range(songs);
  });
}

void FavoritesPage::on_song_double_clicked(const SongItem *item) const {
  auto &player = playlist_player();
  player.set_source(playlist_source_);
  player.play(item->info().mid);
}

void FavoritesPage::on_current_song_changed(const std::shared_ptr<const SongInfo> &info) {
  if (info == nullptr) {
    return;
  }
  current_song_mid_ = info->mid;
}

} // namespace pages
