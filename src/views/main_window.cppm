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

  WindowBackdrop *backdrop_ = nullptr;                    // 窗口背景，铺满整个窗口
  Widget *main_area_ = nullptr;                           // 主内容与播放栏的布局容器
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

MainWindow::MainWindow() : Window(1024, 700) {
  set_background(kWindowBg);

  // reload 界面
  store::user_profile_store->reload();

  // 内容根控件不使用布局：背景铺在最下面，主区域叠在它上面，两者都跟随窗口尺寸
  auto &content = this->content();
  backdrop_ = new WindowBackdrop(&content);
  main_area_ = new Widget(&content);
  main_area_->set_layout(new VBoxLayout());
  navigation_ = new NavigationView(main_area_);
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
  auto profile = std::make_unique<components::UserProfileCard>();
  const bool profile_in_title = set_title_bar_left_widget(*this, profile.get());
  if (profile_in_title) {
    profile.release();
  } else {
    profile.reset();
    new components::UserProfileCard(&navigation);
  }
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
