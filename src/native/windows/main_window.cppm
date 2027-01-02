export module main_window;

import std;
import yuri.core;
import yuri.graphics;
import yuri.platform;
import yuri.ui;
import yuri.views.app;
import yuri.views.pages.detail;
import music.library;
import music.stage;
import music.artwork;
import yuri.views.components.layout.title_bar;
import store;
import player;
import lyrics_window;
import performance_window;
#if defined(__linux__) && !defined(__ANDROID__)
import linux_tray;
#endif

using namespace yuri;
using namespace graphics;
using ui::Widget;
using ui::Window;
using namespace ui::components;

/** 模式切换时只保留一次旧画面，切换结束释放纹理，不在动画的每一帧重排控件。 */
class ThemeTransition final : public Widget {
public:
  ThemeTransition() {
    set_hit_test_mode(ui::HitTestMode::Ignore);
  }

  void reset() {
    animation_manager->cancel(&progress_);
    image_.reset();
  }

  void transition(ui::WindowBase &host, const bool dark) {
    // 以深色圆面的归一化半径计进度。反向时先取出旧遮罩，再抓取其下完整的一帧。
    const float from = image_ ? progress_ : (ui::theme::theme().dark ? 1.f : 0.f);
    reset();
    growing_ = dark;
    const float to = dark ? 1.f : 0.f;
    const float distance = std::abs(to - from);
    if (distance < .001f) return;
    image_ = ui::snapshot(host, ui::theme::theme().colors.page);
    if (!image_) return;
    progress_ = from;
    start_animation(
      from,
      to,
      std::max(100.f, 720.f * distance),
      &progress_,
      ui::animation::CubicBezier(.42f, 0.f, .58f, 1.f)
    );
  }

  void paint(Canvas *canvas) override {
    if (!image_) return;
    if ((growing_ && progress_ >= .99999f) || (!growing_ && progress_ <= .00001f)) {
      image_.reset();
      return;
    }
    // 同一个右上角圆心。深色向外绽放，浅色沿相同轨迹收回。
    const Point origin { std::max(width() - 4.f, 0.f), 4.f };
    const float radius = (std::hypot(origin.x, height() - origin.y) + 1.f) * progress_;
    image_.draw_radial(canvas, local_bounds(), origin, radius, growing_);
  }

private:
  ui::Snapshot image_;
  bool growing_ = false;
  float progress_ = 0.f;
};

/** 只处理原生窗口生命周期、系统标题栏、快捷键和辅助窗口。 */
export class MainWindow final : public Window {
public:
  MainWindow();
  ~MainWindow() override;
  void on_key_release(platform::Key key, platform::Modifiers modifiers) override;
  void on_resize(std::uint32_t width, std::uint32_t height) override;
  void toggle_song_detail();
  void toggle_lyrics_window();
  void show_performance_window();

#if defined(__linux__) && !defined(__ANDROID__)
protected:
  /** 托盘可用时隐藏主窗口，并取消原生关窗请求。 */
  bool on_closing() override;
#endif

private:
#if defined(__linux__) && !defined(__ANDROID__)
  /** 在主线程响应托盘双击，恢复隐藏的窗口或请求焦点。 */
  void activate_from_tray();
#endif

  void apply_theme(bool animate);
  void load_cover(const std::string &mid);
  void close_auxiliary_windows() const;
  void on_performance_closed();

  PageView *pages_ = nullptr;
  ThemeTransition *fade_ = nullptr;
  std::unique_ptr<PerformanceWindow> performance_window_;
  std::unique_ptr<LyricsWindow> lyrics_window_;
  std::shared_ptr<music::ArtworkCache::ImageState> artwork_;
  Connection cover_connection_;
#if defined(__linux__) && !defined(__ANDROID__)
  std::optional<LinuxTray> tray_; // 应用运行期间的系统托盘
  bool hidden_to_tray_ = false;   // 主窗口是否隐藏到托盘
#endif
};

MainWindow::MainWindow() : Window(1080, 740, "yuri-music") {
  auto &state = music::library();
  set_size_limits(464, 470);
  apply_theme(false);
  events().store(state.dark.bind([this, initial = true](bool) mutable {
    if (!initial) apply_theme(true);
    initial = false;
  }));
  const float title_height = install_title_bar(*this);
  auto title = std::make_unique<Widget>();
  title->set_layout(new ui::layout::HBoxLayout());
  ui::dsl::mount_into(*title, views::components::layout::title_bar::create_title_bar());

  auto *notifications = new NotificationContainer();
  notifications->set_margin(ui::layout::Insets(20.f, title_height + 16.f, 20.f, 16.f));
  add_overlay(notifications, { .layer = ui::OverlayLayer::Notification });

  content().set_layout(new ui::layout::LayersLayout());
  pages_ = new PageView(&content());
  auto *browser = ui::dsl::mount_into(*pages_, views::app::create_app());
  auto *detail = ui::dsl::mount_into(*pages_, views::pages::detail::create_detail());
  pages_->add_page("library", *browser);
  pages_->add_page("detail", *detail);
  pages_->show_page("library", false);

  if (!set_title_bar_left_widget(*this, title.get())) {
    title->set_margin(ui::layout::Insets(14.f, 3.f, 0.f, 0.f));
    title->set_horizontal_alignment(ui::layout::HorizontalAlignment::Left);
    title->set_vertical_alignment(ui::layout::VerticalAlignment::Top);
    add_overlay(title.get(), { .layer = ui::OverlayLayer::Decoration });
  }
  title.release();
  fade_ = new ThemeTransition();
  add_overlay(
    fade_,
    { .layer = ui::OverlayLayer::Decoration,
      .anchor = &content(),
      .placement = ui::Placement::Cover }
  );
  connect<&MainWindow::toggle_song_detail>(state.toggle_detail);
  connect<&MainWindow::toggle_lyrics_window>(state.toggle_lyrics);
  connect<&MainWindow::show_performance_window>(state.performance);
  connect<&MainWindow::close_auxiliary_windows>(closed);
  events().store(state.cover.bind([this](const auto &mid) {
    load_cover(mid);
  }));
  on_resize(content_width(), content_height());
  store::user_profile_store->reload();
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
  events().clear();
  performance_window_.reset();
  lyrics_window_.reset();
  player::bass24_player().stop();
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

void MainWindow::apply_theme(const bool animate) {
  auto &state = music::library();
  const bool dark = state.dark.get() || state.detail.get();
  auto theme = dark ? ui::theme::dark_theme() : ui::theme::light_theme();
  auto &c = theme.colors;
  if (dark) {
    c.page = 0xff191623;
    c.text_title = 0xfffff7f6;
    c.text_body = 0xffe1dbe9;
    c.text_muted = 0xffbcb4ca;
    c.accent = 0xffffad95;
    c.accent_hover = 0xffffc6a8;
    c.accent_pressed = 0xffed9689;
    c.accent_fg = 0xff3b1c2d;
    c.avatar_surface = 0xff49394f;
    c.avatar_ring = 0xff67445e;
    c.surface = 0x305c5174;
    c.surface_hover = 0x49796e90;
    c.surface_pressed = 0x60695b7c;
    c.surface_solid = 0xff262238;
    c.track = 0xff69617a;
    c.border = 0x409f91b0;
  } else {
    c.page = 0xfff8f6f9;
    c.text_title = 0xff302637;
    c.text_body = 0xff51455f;
    c.text_muted = 0xff6d6279;
    c.accent = 0xffa83b60;
    c.accent_hover = 0xff963357;
    c.accent_pressed = 0xff86294a;
  }
  if (state.detail.get()) {
    c.text_body = 0xd9ffffff;
    c.text_title = colors::white;
    c.page = 0xff151625;
  }
  if (animate && fade_ && !ui::style::prefers_reduced_motion()) {
    fade_->transition(*this, dark);
  } else if (fade_) {
    fade_->reset();
  }
  set_background(c.page);
  ui::theme::set_theme(theme);
  request_redraw();
}

void MainWindow::load_cover(const std::string &mid) {
  cover_connection_.disconnect();
  artwork_ = music::artwork_cache().get(mid, true);
  cover_connection_ = artwork_->bind([](const auto &image) {
    music::library().artwork = image;
  });
}

void MainWindow::toggle_song_detail() {
  auto &state = music::library();
  const bool open = !state.detail.get();
  auto &audio = player::bass24_player();
  if (
    open
    && (!state.has_song.get() || !audio.current_song() || audio.state() == player::PlaybackState::fetching)
  )
    return;
  pages_->show_page(open ? "detail" : "library", !ui::style::prefers_reduced_motion());
  state.detail = open;
  apply_theme(false);
}

void MainWindow::on_resize(const std::uint32_t width, const std::uint32_t height) {
  Window::on_resize(width, height);
  auto &state = music::library();
  state.compact = width < 846;
  state.narrow = width < 652;
  state.short_window = height < 615;
  music::stage_model().resize(width, height);
}

void MainWindow::on_key_release(const platform::Key key, const platform::Modifiers modifiers) {
  auto &state = music::library();
  switch (key) {
    case platform::Key::Escape:
      if (state.detail.get()) return toggle_song_detail();
      if (state.route.get() == "album") return state.visit("albums");
      if (state.route.get() != "home") return state.visit("home");
      break;
    case platform::Key::Space:
      if (!state.detail.get() && state.panel.get() == "radio") return state.radio_step(0);
      if (state.has_song.get()) return player::bass24_player().toggle();
      break;
    case platform::Key::Left:
      if (!state.detail.get() && state.panel.get() == "radio") return state.radio_step(-1);
      return player::playlist_player().previous();
    case platform::Key::Right:
      if (!state.detail.get() && state.panel.get() == "radio") return state.radio_step(1);
      return player::playlist_player().next();
    default: break;
  }
  Window::on_key_release(key, modifiers);
}

void MainWindow::toggle_lyrics_window() {
  if (!ui::supports_multiple_windows()) return;
  if (!lyrics_window_) {
    lyrics_window_ = std::make_unique<LyricsWindow>();
    lyrics_window_->connect(lyrics_window_->visibility_changed, [](bool active) {
      music::library().lyrics = active;
    });
    lyrics_window_->connect(lyrics_window_->closed, [this] {
      music::library().lyrics = false;
      ui::dispatcher.post([window = std::move(lyrics_window_)] {});
    });
  }
  lyrics_window_->toggle();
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

void MainWindow::on_performance_closed() {
  ui::dispatcher.post([window = std::move(performance_window_)] {});
}

void MainWindow::close_auxiliary_windows() const {
  if (performance_window_) performance_window_->close();
  if (lyrics_window_) lyrics_window_->close();
}
