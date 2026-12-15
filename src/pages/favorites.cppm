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
import player;

using namespace yuri;

using namespace components;
using namespace graphics;
using namespace ui::layout;
using namespace ui::render;
using ui::Widget;
using namespace ui::components;
using namespace player;

constexpr std::string_view kFavoritesName = "我喜欢"; // “我喜欢”歌单的名称

export namespace pages {

class FavoritesPage : public Border {
public:
  /**
   * 创建我喜欢页面。
   * @param parent 父级控件
   */
  explicit FavoritesPage(Widget *parent = nullptr);

  /**
   * 绘制我喜欢背景。
   * @param canvas Skia 绘制画布
   */
  void paint(Canvas *canvas) override;

private:
  /** 同一专辑的歌曲共用一次请求和一张封面。 */
  struct AlbumCover {
    std::vector<SongItem *> rows; // 本页中属于该专辑的歌曲行
    ImagePtr image;               // 已加载的封面
  };

  /**
   * 根据滚动位置检查是否需要加载更多歌曲。
   * @param scroll_offset 当前滚动偏移
   */
  void on_scroll_changed(float scroll_offset);

  /** 请求加载下一页歌曲。 */
  void load_more();

  /** 在后台查找“我喜欢”歌单。 */
  void find_playlist();

  /**
   * 将新加载的歌曲添加到列表。
   * @param songs 后台加载完成时的歌曲快照
   */
  void show_loaded_songs(std::span<const SongInfo> songs);

  /**
   * 获取专辑封面，跨专辑重复或下载失败时用备用地址核对一次。
   * @param song 提供专辑和图片标识的歌曲
   * @param retry 是否正在使用备用地址
   */
  void load_cover(const SongInfo &song, bool retry = false);

  /**
   * 在 UI 线程校验响应并分发给同一专辑的歌曲行。
   * @param album_mid 发起请求的专辑标识
   * @param image 解码结果，失败时为空
   * @param hash 封面响应的摘要
   * @param retry 是否为备用地址返回的结果
   */
  void
  apply_cover(const std::string &album_mid, const ImagePtr &image, std::size_t hash, bool retry);

  /**
   * 处理歌曲行双击事件。
   * @param item 被双击的歌曲行
   */
  void on_song_double_clicked(const SongItem *item);

  /**
   * 打开歌曲行的上下文菜单。
   * @param item 请求菜单的歌曲行
   */
  void on_song_context_menu_requested(const SongItem *item);

  /**
   * 处理歌曲上下文菜单点击。
   * @param index 菜单项索引
   */
  void on_song_context_menu_item_clicked(std::size_t index);

  /**
   * 根据应用级当前歌曲更新页面选中状态。
   * @param info 当前播放歌曲
   */
  void on_current_song_changed(const std::shared_ptr<const SongInfo> &info);

  std::shared_ptr<PlaylistSource> playlist_source_;           // 页面展示的“我喜欢”歌单
  SongItem *selected_item_ {};                                // 当前页面选中的歌曲项
  ScrollArea *items_ {};                                      // 歌曲列表
  std::vector<SongItem *> song_items_;                        // 按列表顺序保存歌曲项
  std::unordered_map<std::string, AlbumCover> covers_;        // 专辑标识对应的封面和歌曲行
  std::unordered_map<std::size_t, std::string> cover_owners_; // 首次收到相同图片数据的专辑
  ContextMenu *song_context_menu_;                            // 挂在根窗口上的歌曲上下文菜单
  const SongItem *context_menu_item_ {};                      // 菜单对应的歌曲行
  std::string current_song_mid_;  // 当前歌曲标识，用于选中稍后显示的歌曲行
  bool finding_playlist_ = false; // 是否正在查找歌单
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的页面存活标记
};

FavoritesPage::FavoritesPage(Widget *parent) :
  Border(parent),
  song_context_menu_(
    new ContextMenu({ ContextMenuItem("下一首播放"), ContextMenuItem("评论") }, this)
  ) {
  set_padding(Insets(28, 24, 34, 12));
  auto *const content = new Widget(this);
  auto *const layout = new VBoxLayout();
  layout->set_spacing(8.0f);
  content->set_layout(layout);

  const auto title = new Label("我喜欢", content);
  title->set_font_size(30);
  title->set_color(from_argb(255, 20, 26, 36));
  title->set_context_alignment(Alignment::CenterLeft);
  title->set_fixed_height(42.0f);

  const auto subtitle = new Label("双击歌曲开始播放，列表会在滚动到底部时继续加载", content);
  subtitle->set_font_size(12.5f);
  subtitle->set_color(from_argb(170, 56, 68, 86));
  subtitle->set_context_alignment(Alignment::CenterLeft);
  subtitle->set_fixed_height(24.0f);

  items_ = new ScrollArea(content);

  // 连接信号
  connect<&FavoritesPage::on_scroll_changed>(items_->scroll_changed);
  connect<&FavoritesPage::on_song_context_menu_item_clicked>(song_context_menu_->item_clicked);
  connect<&FavoritesPage::on_current_song_changed>(bass24_player().song_changed);

  // 只有已登录才能取到“我喜欢”歌单
  bind(store::user_profile_store->logged_in, [this](const bool logged_in) {
    if (logged_in) {
      load_more();
    }
  });
}

void FavoritesPage::paint(Canvas *canvas) {
  Paint fill;
  fill.set_anti_alias(true);
  fill.set_color(from_argb(110, 255, 255, 255));
  canvas->draw_rect(local_bounds(), fill);

  Paint top_light;
  top_light.set_anti_alias(true);
  top_light.set_color(from_argb(34, 255, 255, 255));
  canvas->draw_rect(Rect::make_xywh(0.0f, 0.0f, width_, 92.0f), top_light);
}

void FavoritesPage::on_scroll_changed(const float scroll_offset) {
  const auto item_count = static_cast<int>(song_items_.size());
  if (item_count == 0) {
    return;
  }

  constexpr float kSongItemHeight = 68.0f;
  const int bottom_index = static_cast<int>((scroll_offset + items_->height()) / kSongItemHeight);
  if (item_count - bottom_index <= 5) {
    load_more();
  }
}

void FavoritesPage::load_more() {
  if (playlist_source_) {
    playlist_source_->load_more();
  } else {
    find_playlist();
  }
}

void FavoritesPage::find_playlist() {
  if (finding_playlist_) {
    return;
  }

  finding_playlist_ = true;
  thread_manager->addTask([this, lifetime = std::weak_ptr(lifetime_)] {
    std::optional<PlayListInfo> info;
    try {
      for (const auto &value : qqmusic_api::playlist::get_user_playlists().data.disslist) {
        if (value.diss_name == kFavoritesName) {
          info = PlayListInfo::from_api(value);
          break;
        }
      }
    } catch (const std::exception &error) {
      yuri::warn("查找“我喜欢”歌单失败: {}", error.what());
    }

    ui::dispatcher.post([this, lifetime, info = std::move(info)] mutable {
      if (lifetime.expired()) {
        return;
      }

      finding_playlist_ = false;
      if (info) {
        playlist_source_ = std::make_shared<PlaylistSource>(std::move(*info));
        playlist_source_->connect_page_loaded([this, lifetime](const std::span<SongInfo> songs) {
          // 回调返回后歌单可能继续扩容，直接把本批歌曲的快照交给 UI 线程。
          ui::dispatcher.post([this, lifetime, page = std::vector(songs.begin(), songs.end())] {
            if (!lifetime.expired()) {
              show_loaded_songs(page);
            }
          });
        });
        load_more();
      }
    });
  });
}

void FavoritesPage::show_loaded_songs(const std::span<const SongInfo> songs) {
  for (const auto &song : songs) {
    auto *const item = new SongItem(static_cast<int>(song_items_.size()), song, false, items_);
    connect<&FavoritesPage::on_song_double_clicked>(item->doubleClicked);
    connect<&FavoritesPage::on_song_context_menu_requested>(item->contextMenuRequested);
    song_items_.push_back(item);
    if (!song.album_mid.empty()) {
      auto [it, inserted] = covers_.try_emplace(song.album_mid);
      auto &cover = it->second;
      cover.rows.push_back(item);
      if (inserted) {
        load_cover(song);
      } else {
        item->set_cover(cover.image);
      }
    }
    if (selected_item_ == nullptr && !current_song_mid_.empty() && song.mid == current_song_mid_) {
      selected_item_ = item;
      item->setSelected(true);
    }
  }

  mark_layout_dirty();
}

void FavoritesPage::load_cover(const SongInfo &song, const bool retry) {
  // QQ 音乐的 pmid 在专辑 mid 后附加图片版本号，缺少版本时改用不同尺寸的地址复核。
  const bool versioned =
    song.album_pmid.starts_with(song.album_mid) && song.album_pmid != song.album_mid;
  const auto &id = versioned && !retry ? song.album_pmid : song.album_mid;
  const auto url = qqmusic_api::album::get_album_cover(retry && !versioned ? 150 : 300, id);
  thread_manager->addTask(
    [this, lifetime = std::weak_ptr(lifetime_), album_mid = song.album_mid, url, retry] {
      if (lifetime.expired()) return;
      const auto data = curl::get(url, { { "Referer", "https://y.qq.com/" } });
      if (lifetime.expired()) return;
      auto image = data ? graphics::Image::from_encoded(*data) : nullptr;
      const auto hash = image ? std::hash<std::string_view> {}(*data) : 0;
      ui::dispatcher.post([this, lifetime, album_mid, retry, hash, image = std::move(image)] {
        if (!lifetime.expired()) apply_cover(album_mid, image, hash, retry);
      });
    }
  );
}

void FavoritesPage::apply_cover(
  const std::string &album_mid,
  const ImagePtr &image,
  const std::size_t hash,
  const bool retry
) {
  auto &cover = covers_.at(album_mid);
  if (!retry) {
    if (!image) {
      load_cover(cover.rows.front()->info(), true);
      return;
    }
    // 先返回的也可能是错图，两个专辑都复核一次。摘要只用于触发复核，不用作缓存键。
    auto [owner, inserted] = cover_owners_.try_emplace(hash, album_mid);
    if (!inserted) {
      if (!owner->second.empty()) {
        load_cover(covers_.at(owner->second).rows.front()->info(), true);
        owner->second.clear();
      }
      load_cover(cover.rows.front()->info(), true);
      return;
    }
  }
  if (!image) return;
  cover.image = image;
  for (auto *const row : cover.rows) {
    row->set_cover(image);
  }
}

void FavoritesPage::on_song_double_clicked(const SongItem *item) {
  auto &player = playlist_player();
  player.set_source(playlist_source_);
  player.play(item->info().mid);
}

void FavoritesPage::on_song_context_menu_requested(const SongItem *item) {
  if (item != nullptr) {
    context_menu_item_ = item;
    song_context_menu_->popup_at_cursor();
  }
}

void FavoritesPage::on_song_context_menu_item_clicked(const std::size_t index) {
  if (index == 0 && context_menu_item_) {
    playlist_player().enqueue_next(context_menu_item_->info());
  }
  context_menu_item_ = nullptr;
}

void FavoritesPage::on_current_song_changed(const std::shared_ptr<const SongInfo> &info) {
  if (info == nullptr) {
    return;
  }
  current_song_mid_ = info->mid;
  const auto selected = std::ranges::find_if(song_items_, [&info](const SongItem *item) {
    return item->info().mid == info->mid;
  });

  SongItem *const next_selected = selected == song_items_.end() ? nullptr : *selected;
  if (selected_item_ != nullptr && selected_item_ != next_selected) {
    selected_item_->setSelected(false);
  }
  selected_item_ = next_selected;
  if (selected_item_ != nullptr) {
    selected_item_->setSelected(true);
  }
}

} // namespace pages
