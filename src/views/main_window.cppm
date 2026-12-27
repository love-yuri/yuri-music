//
// Created by yuri on 2026/2/1.
//
export module main_window;

import components;
import lyrics_window;
import pages;
import performance_window;
import yuri.core;
import yuri.graphics;
import yuri.platform;
import std;
import yuri.ui;
import player;
import store;

#if defined(__linux__) && !defined(__ANDROID__)
import linux_tray;
#endif

using namespace yuri;

using namespace graphics;
using ui::Widget;
using ui::Window;
using namespace ui::components;
using namespace ui::layout;

constexpr Color kWindowBg = from_argb(255, 238, 243, 249); // 窗口背景色
constexpr Color kGlowRose = from_argb(58, 255, 82, 132);   // 玫红柔光色
constexpr Color kGlowCyan = from_argb(46, 38, 189, 220);   // 青色柔光色
constexpr Color kGlowAmber = from_argb(34, 255, 184, 84);  // 琥珀柔光色

/**
 * 绘制带边界的柔光椭圆。
 *
 * @param canvas 目标画布。
 * @param rect 椭圆边界。
 * @param color 填充颜色。
 * @param sigma 模糊半径。
 */
void draw_blurred_oval(Canvas *canvas, const Rect &rect, Color color, float sigma);

/** 主窗口的背景：三团柔光和细横线，铺满窗口，画在全部内容之下，不参与鼠标分发。 */
class WindowBackdrop final : public Widget {
public:
  using Widget::Widget;

  /**
   * 绘制柔光和横线。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;
};

/** 详情页左上角的收起按钮，和账号资料共用标题栏左侧位置。 */
class CollapseButton final : public Button {
public:
  /**
   * 创建收起按钮。
   * @param parent 标题栏插件或详情页
   */
  explicit CollapseButton(Widget *parent);

  /**
   * 绘制向下的箭头。
   * @param canvas 目标画布
   */
  void paint(Canvas *canvas) override;
};

export class MainWindow final : public Window {
public:
  /** 创建主窗口和页面结构。 */
  MainWindow();

  /** 窗口销毁时停止播放。 */
  ~MainWindow() override;

  /** 打开渲染性能监测窗口，已打开时仅请求焦点。 */
  void show_performance_window();

  /** 切换桌面歌词窗口的显示状态。 */
  void toggle_lyrics_window();

  /**
   * 在播放详情页处理返回和播放快捷键。
   * @param key 松开的按键
   * @param modifiers 修饰键
   */
  void on_key_release(platform::Key key, platform::Modifiers modifiers) override;

  /** 窗口尺寸变化后让背景和主区域铺满窗口。 */
  void on_resize(std::uint32_t width, std::uint32_t height) override;

protected:
#if defined(__linux__) && !defined(__ANDROID__)
  /** 托盘可用时隐藏主窗口，并取消原生关窗请求。 */
  bool on_closing() override;
#endif

private:
#if defined(__linux__) && !defined(__ANDROID__)
  /** 在主线程响应托盘双击，恢复隐藏的窗口或请求焦点。 */
  void activate_from_tray();
#endif

  /**
   * 创建侧栏和各个页面，并绑定导航按钮。
   * @param title_height 标题栏占用的顶部高度
   */
  void setup_navigation(float title_height);

  /**
   * 注册页面并创建与其关联的侧栏按钮。
   *
   * @param id 页面标识。
   * @param label 按钮文字。
   * @param icon SVG 图标路径。
   * @param page 页面控件。
   */
  void add_page(std::string_view id, std::string_view label, std::string_view icon, Widget &page);

  /**
   * 更新侧栏按钮选中状态。
   * @param id 当前页面标识。
   */
  void on_page_changed(std::string_view id) const;

  /** 主窗口关闭时一并关闭辅助窗口，应用随之退出。 */
  void close_auxiliary_windows() const;

  /** 渲染性能窗口关闭后，在下一次事件循环释放它。 */
  void on_performance_closed();

  /** 切换到设置页。 */
  void show_settings_page() const;

  /** 切换播放详情和原来的浏览页面。 */
  void toggle_song_detail();

  /**
   * 深色封面背景上使用浅色窗口图标，返回浏览页面时恢复原配色。
   * @param active 是否显示播放详情
   */
  void set_detail_theme(bool active);

  std::optional<ui::theme::Theme> browser_theme_;         // 进入详情前的界面主题
  Widget *profile_ = nullptr;                             // 标题栏用户资料
  CollapseButton *collapse_ = nullptr;                    // 返回浏览页面
  WindowBackdrop *backdrop_ = nullptr;                    // 窗口背景，铺满整个窗口
  Widget *main_area_ = nullptr;                           // 主内容与播放栏的布局容器
  PageView *content_pages_ = nullptr;                     // 浏览界面与歌曲详情的切换容器
  pages::SongDetailPage *song_detail_ = nullptr;          // 当前播放歌曲的详情页
  NavigationView *navigation_ = nullptr;                  // 侧栏和页面容器
  components::PlayerBar *player_bar_ = nullptr;           // 底部播放栏
  std::unique_ptr<PerformanceWindow> performance_window_; // 渲染性能监测窗口
  std::unique_ptr<LyricsWindow> lyrics_window_;           // 桌面歌词窗口
#if defined(__linux__) && !defined(__ANDROID__)
  std::optional<LinuxTray> tray_; // 应用运行期间的系统托盘
  bool hidden_to_tray_ = false;   // 主窗口是否隐藏到托盘
#endif

  std::unordered_map<std::string_view, components::MenuButton *> menu_buttons_; // 导航按钮集合

  static constexpr auto kHomeSvg = "resources/svg/home.svg";           // 首页图标路径
  static constexpr auto kRecommendSvg = "resources/svg/recommend.svg"; // 推荐图标路径
  static constexpr auto kBrowseSvg = "resources/svg/browse.svg";       // 浏览图标路径
  static constexpr auto kSearchSvg = "resources/svg/search.svg";       // 搜索图标路径
  static constexpr auto kLibrarySvg = "resources/svg/library.svg";     // 音乐库图标路径
  static constexpr auto kFavoritesSvg = "resources/svg/favorites.svg"; // 我喜欢图标路径
  static constexpr auto kRecentSvg = "resources/svg/recent.svg";       // 最近播放图标路径
  static constexpr auto kSettingsSvg = "resources/svg/settings.svg";   // 设置图标路径
  static constexpr auto kRadioSvg = "resources/svg/radio.svg";         // 电台图标路径
  static constexpr std::string_view kSettingsPage = "settings";        // 设置页标识
};

CollapseButton::CollapseButton(Widget *parent) : Button("", parent) {
  set_fixed_size(34.f, 32.f);
  set_cursor(ui::CursorShape::Hand);
}

void CollapseButton::paint(Canvas *canvas) {
  if (is_hovered()) {
    canvas->draw_circle(
      17.f, 16.f, 15.f, ui::render::PaintDesc { .color = is_pressed() ? 0x42ffffffu : 0x20ffffffu }
    );
  }
  Paint stroke = ui::render::PaintDesc {
    .color = 0xe6ffffff, .stroke_width = 2.4f, .style = PaintStyle::Stroke
  };
  stroke.set_stroke_cap(StrokeCap::Round);
  stroke.set_stroke_join(StrokeJoin::Round);
  static const auto arrow =
    PathBuilder().move_to(9.f, 13.f).line_to(17.f, 20.f).line_to(25.f, 13.f).detach();
  canvas->draw_path(arrow, stroke);
}

MainWindow::MainWindow() : Window(1024, 700) {
  set_background(kWindowBg);

  // reload 界面
  store::user_profile_store->reload();

  // 内容根控件不使用布局：背景铺在最下面，主区域叠在它上面，两者都跟随窗口尺寸
  auto &content = this->content();
  backdrop_ = new WindowBackdrop(&content);
  main_area_ = new Widget(&content);
  main_area_->set_layout(new VBoxLayout());
  content_pages_ = new PageView(main_area_);
  navigation_ = new NavigationView(content_pages_);
  navigation_->set_min_left_width(174.0f);
  navigation_->set_max_left_width(286.0f);
  navigation_->set_handle_visible(false);

  // 背景和侧栏铺到窗口顶端，页面的滚动和交互区域避开窗口按钮。
  const float title_height = install_title_bar(*this);
  navigation_->pages().set_margin(Insets::from_top(title_height));

  // 通知挂在窗口的覆盖层上，从右上角出现；之后挂上的浮层和菜单绘制在它之上
  auto *const notifications = new NotificationContainer();
  notifications->set_margin(Insets(20.0f, title_height + 16.0f, 20.0f, 16.0f));
  add_overlay(notifications, { .layer = ui::OverlayLayer::Notification });

  player_bar_ = new components::PlayerBar(main_area_);
  song_detail_ =
    new pages::SongDetailPage(content_pages_, title_height, player_bar_->cover_image());
  content_pages_->add_page("navigation", *navigation_);
  content_pages_->add_page("song_detail", *song_detail_);
  content_pages_->show_page("navigation", false);
  connect<&MainWindow::toggle_song_detail>(player_bar_->cover_clicked);
  connect<&MainWindow::toggle_lyrics_window>(song_detail_->lyrics_clicked);

  setup_navigation(title_height);
  navigation_->pages().show_page("home");
  on_resize(content_width(), content_height());

  // 注入组件
  injector->add_singleton(player_bar_);

  // 主窗口是应用退出的依据，它关闭后辅助窗口不再保留
  connect<&MainWindow::close_auxiliary_windows>(closed);
#if defined(__linux__) && !defined(__ANDROID__)
  tray_.emplace(
    [this] {
      ui::dispatcher.post([this] {
        activate_from_tray();
      });
    },
    [this] {
      ui::dispatcher.post([this] {
        close();
      });
    }
  );
#endif
}

MainWindow::~MainWindow() {
  set_detail_theme(false);
#if defined(__linux__) && !defined(__ANDROID__)
  tray_.reset();
#endif
  player::bass24_player().stop();
  // 事件循环已经退出，辅助窗口随之销毁，关闭后不再需要推迟析构
  events().clear();
  performance_window_.reset();
  lyrics_window_.reset();
}

void MainWindow::on_resize(const std::uint32_t width, const std::uint32_t height) {
  Window::on_resize(width, height);
  backdrop_->set_geometry(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
  main_area_->set_geometry(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
}

void MainWindow::show_performance_window() {
  if (!ui::supports_multiple_windows()) return;
  if (performance_window_) {
    performance_window_->focus();
    return;
  }

  performance_window_ = std::make_unique<PerformanceWindow>();
  connect<&MainWindow::on_performance_closed>(performance_window_->closed);
  performance_window_->show();
}

void MainWindow::toggle_lyrics_window() {
  if (!ui::supports_multiple_windows()) return;
  if (!lyrics_window_) {
    lyrics_window_ = std::make_unique<LyricsWindow>();
    // 订阅跟随歌词窗口释放，隐藏或关闭时同步取消播放栏的选中状态。
    lyrics_window_->connect<&components::PlayerBar::set_lyrics_active>(
      lyrics_window_->visibility_changed, player_bar_
    );
    lyrics_window_->connect<&pages::SongDetailPage::set_lyrics_active>(
      lyrics_window_->visibility_changed, song_detail_
    );
    lyrics_window_->connect(lyrics_window_->closed, [this] {
      // 立即腾出窗口引用供下次开启，等原生窗口释放完毕再析构。
      ui::dispatcher.post([window = std::move(lyrics_window_)] {});
    });
  }
  lyrics_window_->toggle();
}

void MainWindow::on_performance_closed() {
  // 关闭信号发出时窗口仍在释放渲染资源，推迟到下一轮事件循环再析构
  ui::dispatcher.post([this] {
    performance_window_.reset();
  });
}

void MainWindow::show_settings_page() const {
  navigation_->pages().show_page(kSettingsPage);
}

void MainWindow::set_detail_theme(const bool active) {
  // 框架自绘标题栏从当前主题读取图标颜色，系统标题栏无需适配。
  if (!profile_ || active == browser_theme_.has_value()) return;
  if (active) {
    browser_theme_ = ui::theme::theme();
    auto theme = *browser_theme_;
    theme.colors.text_body = 0xd9ffffff;
    theme.colors.text_title = colors::white;
    ui::theme::set_theme(theme);
  } else {
    ui::theme::set_theme(*browser_theme_);
    browser_theme_.reset();
  }
}

void MainWindow::toggle_song_detail() {
  const bool opening = !song_detail_->visible();
  const auto &audio = player::bass24_player();
  if (opening && (!audio.current_song() || audio.state() == player::PlaybackState::fetching))
    return;

  set_detail_theme(opening);
  set_background(opening ? pages::SongDetailPage::kBackground : kWindowBg);
  player_bar_->set_detail_active(opening);
  backdrop_->set_visible(!opening);
  if (profile_) profile_->set_visible(!opening);
  collapse_->set_visible(opening);
  content_pages_->show_page(opening ? "song_detail" : "navigation");
  if (opening) song_detail_->open();
}

void MainWindow::on_key_release(const platform::Key key, const platform::Modifiers modifiers) {
  if (song_detail_->visible()) {
    switch (key) {
      case platform::Key::Escape: return toggle_song_detail();
      case platform::Key::Space: return player::bass24_player().toggle();
      case platform::Key::Left: return player::playlist_player().previous();
      case platform::Key::Right: return player::playlist_player().next();
      default: break;
    }
  }
  Window::on_key_release(key, modifiers);
}

void MainWindow::close_auxiliary_windows() const {
  if (performance_window_) {
    performance_window_->close();
  }
  if (lyrics_window_) {
    lyrics_window_->close();
  }
}

#if defined(__linux__) && !defined(__ANDROID__)
bool MainWindow::on_closing() {
  if (!tray_->registered()) {
    return true;
  }
  hidden_to_tray_ = true;
  hide();
  return false;
}

void MainWindow::activate_from_tray() {
  if (should_close()) {
    return;
  }
  if (hidden_to_tray_) {
    hidden_to_tray_ = false;
    show();
  } else {
    focus();
  }
}
#endif

void MainWindow::setup_navigation(const float title_height) {
  auto &sidebar = navigation_->sidebar();
  auto *const layout = new VBoxLayout(VerticalAlignment::Top);
  layout->set_spacing(8.0f);
  auto &navigation = navigation_->navigation();
  navigation.set_layout(layout);

  // 标题栏左侧的插件位放用户资料；平台不支持自绘标题栏时退回侧栏顶部。
  auto title = std::make_unique<Widget>();
  const bool profile_in_title = set_title_bar_left_widget(*this, title.get());
  if (profile_in_title) {
    auto *const slot = title.release();
    slot->set_layout(new HBoxLayout());
    profile_ = new components::UserProfileCard(slot);
    collapse_ = new CollapseButton(slot);
  } else {
    new components::UserProfileCard(&navigation);
    collapse_ = new CollapseButton(song_detail_);
    collapse_->set_geometry(14.f, 4.f, 34.f, 32.f);
  }
  collapse_->set_visible(false);
  connect<&MainWindow::toggle_song_detail>(collapse_->clicked);
  sidebar.set_padding(Insets(22, title_height + (profile_in_title ? 10 : 22), 22, 18));

  auto *const pages = &navigation_->pages();
  connect<&MainWindow::on_page_changed>(pages->page_changed);
  add_page("home", "首页", kHomeSvg, *new pages::HomePage(pages));
  add_page("recommend", "推荐", kRecommendSvg, *new pages::RecommendPage(pages));
  add_page("browse", "浏览", kBrowseSvg, *new pages::BrowsePage(pages));
  add_page("search", "搜索", kSearchSvg, *new pages::SearchPage(pages));
  auto *const library_page = new pages::LibraryPage(pages);
  connect<&MainWindow::show_settings_page>(library_page->profile_button().clicked);
  add_page("library", "音乐库", kLibrarySvg, *library_page);
  add_page("radio", "电台", kRadioSvg, *new pages::RadioPage(pages));

  auto *const favorites_page = new pages::FavoritesPage(pages);
  auto *const playlist = &player::playlist_player();
  connect<&player::PlaylistPlayer::previous>(player_bar_->previous_clicked, playlist);
  connect<&player::PlaylistPlayer::next>(player_bar_->next_clicked, playlist);
  // 播放栏的歌词按钮开关桌面歌词窗口
  connect<&MainWindow::toggle_lyrics_window>(player_bar_->lyrics_clicked);

  add_page("favorites", "我喜欢", kFavoritesSvg, *favorites_page);
  add_page("recent", "最近播放", kRecentSvg, *new pages::RecentPage(pages));

  auto *const settings_page = new pages::SettingsPage(pages);
  connect<&MainWindow::show_performance_window>(settings_page->performance_button().clicked);
  add_page(kSettingsPage, "设置", kSettingsSvg, *settings_page);
}

void MainWindow::add_page(
  const std::string_view id,
  const std::string_view label,
  const std::string_view icon,
  Widget &page
) {
  auto *const button = new components::MenuButton(label, icon, &navigation_->navigation());
  navigation_->add_page(id, page, *button);
  menu_buttons_.emplace(id, button);
}

void MainWindow::on_page_changed(const std::string_view id) const {
  for (const auto &[menu_id, button] : menu_buttons_) {
    button->setActive(menu_id == id);
  }
}

void WindowBackdrop::paint(Canvas *canvas) {
  const float window_width = width();
  const float window_height = height();

  constexpr auto rose_bounds = Rect::make_xywh(-120.0f, -92.0f, 430.0f, 260.0f);
  const auto cyan_bounds = Rect::make_xywh(window_width - 320.0f, 48.0f, 420.0f, 260.0f);
  const auto amber_bounds =
    Rect::make_xywh(window_width * 0.28f, window_height - 160.0f, 360.0f, 220.0f);
  draw_blurred_oval(canvas, rose_bounds, kGlowRose, 42.0f);
  draw_blurred_oval(canvas, cyan_bounds, kGlowCyan, 48.0f);
  draw_blurred_oval(canvas, amber_bounds, kGlowAmber, 46.0f);

  Paint grain;
  grain.set_color(from_argb(18, 255, 255, 255));
  for (int row = 0; row < 12; ++row) {
    const float line_y = static_cast<float>(row) * 58.0f + 18.0f;
    canvas->draw_rect(Rect::make_xywh(0, line_y, window_width, 1.0f), grain);
  }

  // 侧栏、页面和窗口按钮共用连续的底色，滚动和切页不会在标题栏下方露出接缝。
  canvas->draw_rect(
    local_bounds(), ui::render::PaintDesc { .color = ui::theme::theme().colors.page }
  );
}

void draw_blurred_oval(
  Canvas *const canvas,
  const Rect &rect,
  const Color color,
  const float sigma
) {
  const auto bounds = rect.make_outset(sigma * 3.0f, sigma * 3.0f);
  Paint layer;
  layer.set_blur_sigma(sigma);
  Paint fill;
  fill.set_color(color);

  // 使用独立图层限制模糊范围，避免柔光影响其他绘制内容
  canvas->save_layer(&bounds, &layer);
  canvas->draw_oval(rect, fill);
  canvas->restore();
}
