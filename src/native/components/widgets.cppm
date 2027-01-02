export module music.widgets;

import std;
import yuri.ui;
import yuri.graphics;
import yuri.core;
import yuri.utils;
import components;
import store;
import player;
import music.library;
import music.artwork;

using namespace yuri;
using namespace yuri::graphics;
using ui::Widget;
using ui::render::PaintDesc;
using ui::animation::CubicBezier;

namespace music {

using ui::components::Button;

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

private:
  CachedPath arrow_ {
    PathBuilder().move_to(9.f, 13.f).line_to(17.f, 20.f).line_to(25.f, 13.f).detach()
  };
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
  canvas->draw_path(arrow_, stroke);
}

/** 图形只负责显示，路由、点击和排版由模板指定。 */
class Icon final : public Widget {
public:
  using Widget::Widget;

  void set_symbol(const std::string &name) {
    icon_.emplace("resources/svg/" + name + ".svg");
    icon_->move(0.f, 0.f);
    request_repaint();
  }

  void set_active(const bool value) {
    if (value == active_) return;
    active_ = value;
    if (ui::style::prefers_reduced_motion()) {
      level_ = value ? 1.f : 0.f;
      request_repaint();
      return;
    }
    start_animation(level_, value ? 1.f : 0.f, 225.f, &level_, CubicBezier::EaseOut());
  }

  void paint(Canvas *canvas) override {
    if (!icon_ || !icon_->valid()) return;
    const auto &palette = ui::theme::theme().colors;
    icon_->set_color(lerp_premul(palette.text_body, palette.accent, level_));
    const float factor =
      std::min(width() / icon_->width(), height() / icon_->height()) * (.89f + .096f * level_);
    canvas->save();
    canvas->translate(
      (width() - icon_->width() * factor) * .5f, (height() - icon_->height() * factor) * .5f
    );
    canvas->scale(factor, factor);
    icon_->draw(canvas);
    canvas->restore();
  }

private:
  std::optional<ui::render::RenderSvg> icon_;
  bool active_ = false;
  float level_ = 0;
};

/** 固定方形命中区，圆形悬停背景不随外层标题栏高度拉伸。 */
class RoundAction final : public ui::MouseWidget {
public:
  enum class Kind { Heart, Refresh };
  using Hint = std::shared_ptr<ui::Property<std::string>>;

  RoundAction(Kind kind, Hint hint, Widget *parent) :
    MouseWidget(parent), kind_(kind), hint_(std::move(hint)),
    icon_(kind == Kind::Heart ? "resources/svg/favorites.svg" : "resources/svg/refresh.svg") {
    set_fixed_size(36.f, 36.f);
    set_cursor(ui::CursorShape::Hand);
    if (kind == Kind::Heart) {
      filled_.emplace("resources/svg/heart_filled.svg");
      connect(library().favorites.changed, [this](std::string_view mid) {
        if (mid.empty() || mid == mid_) sync_heart(!mid.empty());
      });
    }
  }

  std::function<void()> action;

  void set_mid(const std::string &mid) {
    mid_ = mid;
    sync_heart(false);
  }

  void set_busy(bool value) {
    if (value == busy_) return;
    busy_ = value;
    *hint_ = value ? "正在刷新…" : "刷新";
    if (value) spin();
    request_repaint();
  }

  void paint(Canvas *canvas) override {
    const auto &theme = ui::theme::theme();
    const bool heart = kind_ == Kind::Heart;
    const Color tint = heart ? (theme.dark ? 0xffff8294u : 0xffce335au) : theme.colors.accent;
    const auto center = local_bounds();
    const float x = center.center_x(), y = center.center_y();
    const bool pressed = is_pressed() && is_hovered();
    if (hover_ > .001f || pressed) {
      const auto fill = with_alpha_f(tint, pressed ? .23f : (theme.dark ? .145f : .095f) * hover_);
      canvas->draw_circle(x, y, 17.f, PaintDesc { .color = fill });
    }
    const float pi = std::numbers::pi_v<float>;
    const float bounce = std::sin(pulse_ * pi);
    const float side =
      (heart ? 20.f : 21.f) * (pressed ? .88f : 1.f + .055f * hover_ + .18f * bounce);
    auto &shape = (heart && liked_) ? *filled_ : icon_;
    Color ink = lerp_premul(theme.colors.text_body, tint, hover_);
    if ((heart && liked_) || (!heart && busy_)) ink = tint;
    shape.set_color(busy_ && heart ? with_alpha_f(ink, .78f) : ink);
    canvas->save();
    canvas->translate(x, y);
    if (!heart) canvas->rotate(hover_ * 32.f + turn_ * 360.f);
    canvas->scale(side / 24.f, side / 24.f);
    canvas->translate(-12.f, -12.f);
    shape.draw(canvas);
    canvas->restore();
    if (heart && liked_ && pulse_ > 0 && pulse_ < 1.f) {
      // 只在用户主动收藏时出现一圈短促星点，首次挂载保持静止。
      for (int i = 0; i < 6; ++i) {
        const float a = pi / 3.f * i + .32f;
        const float d = 10.f + 7.f * pulse_;
        canvas->draw_circle(
          x + d * std::cos(a),
          y + d * std::sin(a),
          1.3f * bounce,
          PaintDesc { .color = with_alpha_f(tint, bounce) }
        );
      }
    }
    if (!heart && busy_ && turn_ >= 1.f && !ui::style::prefers_reduced_motion()) spin();
  }

protected:
  void on_mouse_enter(float, float) override {
    hover(1.f);
  }

  void on_mouse_leave(float, float) override {
    hover(0.f);
  }

  bool on_mouse_press(ui::MouseButton button, float, float) override {
    if (button != ui::MouseButton::Left) return false;
    request_repaint();
    return true;
  }

  bool on_mouse_release(ui::MouseButton button, float, float) override {
    if (button != ui::MouseButton::Left) return false;
    request_repaint();
    // 点击可能立即卸载自己所在的行。先复制回调，点击不会继续触发父行播放。
    if (!busy_ && is_hovered() && action) {
      auto call = action;
      call();
    }
    return true;
  }

  void on_mouse_cancel(ui::MouseButton) override {
    request_repaint();
  }

private:
  void sync_heart(const bool animate) {
    const auto &list = library().favorites;
    const bool previous = liked_;
    liked_ = list.liked(mid_);
    busy_ = list.pending(mid_);
    *hint_ = busy_ ? "正在同步…" : (liked_ ? "取消喜欢" : "加入我喜欢");
    if (!animate || ui::style::prefers_reduced_motion()) {
      animation_manager->cancel(&pulse_);
      pulse_ = 1.f;
    } else if (previous != liked_) {
      pulse_ = 0.f;
      start_animation(0.f, 1.f, 345.f, &pulse_, CubicBezier::EaseOut());
    }
    request_repaint();
  }

  void hover(float target) {
    if (ui::style::prefers_reduced_motion()) {
      hover_ = target;
      request_repaint();
    } else
      start_animation(hover_, target, 185.f, &hover_, CubicBezier::EaseOut());
  }

  void spin() {
    if (ui::style::prefers_reduced_motion()) return;
    turn_ = 0.f;
    start_animation(0.f, 1.f, 800.f, &turn_, CubicBezier(0, 0, 1, 1));
  }

  Kind kind_;
  Hint hint_;
  ui::render::RenderSvg icon_;
  std::optional<ui::render::RenderSvg> filled_;
  std::string mid_;
  bool busy_ = false, liked_ = false;
  float turn_ = 0.f, pulse_ = 1.f, hover_ = 0.f;
};

struct CoverActions {
  std::function<void()> click, previous, next;
};

/** 小封面与刷歌共用图片、裁剪和淡入，只有可滑动的封面持有手势回调。 */
class Sleeve final : public ui::MouseWidget {
public:
  explicit Sleeve(Widget *parent) : MouseWidget(parent) {
  }

  Sleeve(std::shared_ptr<const CoverActions> actions, Widget *parent) :
    MouseWidget(parent), actions_(std::move(actions)) {
  }

  void set_key(const std::string &mid) {
    auto next = artwork_cache().get(mid, actions_ != nullptr);
    if (next == source_) return;
    if (actions_ && source_ && !ui::style::prefers_reduced_motion()) {
      last_ = image_;
      change_ = 0.f;
      start_animation(0.f, 1.f, 450.f, &change_, CubicBezier::EaseOut());
    }
    image_.reset();
    connection_.disconnect();
    source_ = std::move(next);
    connection_ = source_->bind([this](const auto &image) {
      show_image(image);
    });
  }

  void show_image(const ImagePtr &image) {
    image_ = image;
    if (image_ && !ui::style::prefers_reduced_motion()) {
      fade_ = 0.f;
      start_animation(0.f, 1.f, 285.f, &fade_, CubicBezier::EaseOut());
    } else {
      fade_ = 1.f;
    }
    request_repaint();
  }

  void paint(Canvas *c) override {
    const auto area = bounds_for_cover();
    if (area.is_empty()) return;
    const auto side = area.width();
    auto radius = actions_ ? 17.f : std::min(10.f, side * .17f);
    c->save();
    if (actions_) {
      c->translate(offset_ + (1.f - change_) * 41.f * direction_, 0.f);
      c->translate(width() * .5f, height() * .5f);
      c->rotate(offset_ * .025f + (1.f - change_) * 3.f * direction_);
      c->translate(-width() * .5f, -height() * .5f);
      for (int i = 1; i <= 12; ++i) {
        const float spread = i * 1.65f;
        const auto shadow = area.make_outset(spread, spread).make_offset(0.f, 8.f);
        const auto tint = with_alpha(0xff1f0d2eu, static_cast<int>(8.f / (1.f + i * .5f)));
        c->draw_round_rect(shadow, radius + spread, radius + spread, PaintDesc { .color = tint });
      }
    }
    c->save();
    c->clip_rrect(RRect::make_rect_xy(area, radius, radius));
    if (last_ && change_ < 1.f)
      c->draw_image_rect(last_, area);
    else {
      last_.reset();
      if (!image_ || fade_ < 1.f) ArtworkCache::fallback(c, area);
    }
    if (image_) c->draw_image_rect(image_, area, fade_);
    c->restore();
    c->draw_round_rect(
      area,
      radius,
      radius,
      PaintDesc { .color = 0x24ffffff, .stroke_width = 1.f, .style = PaintStyle::Stroke }
    );
    c->restore();
  }

protected:
  bool on_mouse_press(ui::MouseButton button, float x, float y) override {
    if (!actions_ || button != ui::MouseButton::Left || !bounds_for_cover().contains(x, y))
      return false;
    animation_manager->cancel(&offset_);
    start_ = x;
    start_y_ = y;
    dragging_ = true;
    return true;
  }

  bool on_mouse_move(float x, float) override {
    if (!dragging_) return false;
    offset_ = std::clamp((x - start_) * .57f, -140.f, 140.f);
    request_repaint();
    return true;
  }

  bool on_mouse_release(ui::MouseButton button, float x, float y) override {
    if (button != ui::MouseButton::Left || !dragging_) return false;
    stop_drag();
    const float delta = x - start_;
    if (std::abs(delta) > 44.f && std::abs(delta) > std::abs(y - start_y_)) {
      direction_ = delta < 0 ? 1.f : -1.f;
      const auto &action = delta < 0 ? actions_->next : actions_->previous;
      if (action) action();
    } else if (std::hypot(delta, y - start_y_) < 6.f && bounds_for_cover().contains(x, y)) {
      if (actions_->click) actions_->click();
    }
    return true;
  }

  void on_mouse_cancel(ui::MouseButton) override {
    if (dragging_) stop_drag();
  }

private:
  [[nodiscard]] Rect bounds_for_cover() const {
    const auto side = std::min({ width(), height(), actions_ ? 400.f : 110.f });
    return Rect::make_xywh((width() - side) * .5f, (height() - side) * .5f, side, side);
  }

  void stop_drag() {
    dragging_ = false;
    if (ui::style::prefers_reduced_motion())
      offset_ = 0.f;
    else
      start_animation(offset_, 0.f, 310.f, &offset_, CubicBezier::EaseOut());
  }

  std::shared_ptr<const CoverActions> actions_;
  bool dragging_ = false;
  float start_ = 0.f, start_y_ = 0.f, offset_ = 0.f, direction_ = 1.f;
  float fade_ = 1.f, change_ = 1.f;
  std::shared_ptr<ArtworkCache::ImageState> source_;
  ImagePtr image_, last_;
  Connection connection_;
};

/** 主播放键与发现页共用按键反馈和加载状态，布局尺寸与图标由 Vue 指定。 */
class PlayKey final : public controls::player_bar::TransportButton {
public:
  using Symbol = controls::player_bar::TransportIcon;

  explicit PlayKey(Widget *parent) : TransportButton(Symbol::Play, true, parent) {
  }

  void set_playing(bool playing) {
    playing_ = playing;
    sync();
  }

  void set_loading(bool loading) {
    loading_ = loading;
    sync();
  }

private:
  void sync() {
    set_icon(loading_ ? Symbol::Loading : playing_ ? Symbol::Pause : Symbol::Play);
  }

  bool playing_ = false, loading_ = false;
};

class SkipKey final : public controls::player_bar::TransportButton {
public:
  using Symbol = controls::player_bar::TransportIcon;

  explicit SkipKey(Widget *parent) : TransportButton(Symbol::Next, false, parent) {
  }

  void set_previous(bool previous) {
    set_icon(previous ? Symbol::Previous : Symbol::Next);
  }
};

/** 进度条只在浏览页播放时唤醒，歌词页用自己的帧时钟。 */
class Timeline final : public controls::player_bar::PlayerSlider {
public:
  explicit Timeline(Widget *parent) : PlayerSlider(Mode::Seek, parent) {
    auto &audio = player::bass24_player();
    connect(seek_preview, [this](float ratio) {
      show_elapsed(duration_ * ratio);
    });
    connect(value_changed, [this, &audio](float ratio) {
      audio.seek(audio.duration() * ratio);
      set_position(audio.position());
    });
    connect(audio.state_changed, [this](auto) {
      sync();
    });
    connect(audio.seeked, [this] {
      sync();
    });
    bind(library().detail, [this](bool) {
      sync();
    });
  }

  ~Timeline() override {
    stop_timer();
  }

private:
  static std::string format_time(int seconds) {
    return std::format("{}:{:02}", seconds / 60, seconds % 60);
  }

  void show_elapsed(double seconds) {
    const auto current = static_cast<int>(seconds);
    if (current == elapsed_) return;
    elapsed_ = current;
    library().elapsed = format_time(current);
  }

  void set_position(double seconds) {
    set_value(duration_ > .001 ? static_cast<float>(seconds / duration_) : 0.f);
    if (!is_pressed()) show_elapsed(seconds);
  }

  void sync() {
    auto &audio = player::bass24_player();
    duration_ = audio.duration();
    library().duration = format_time(static_cast<int>(std::lround(duration_)));
    set_position(audio.position());
    if (audio.state() != player::PlaybackState::playing || library().detail.get()) {
      stop_timer();
    } else if (!tick_) {
      auto token = std::weak_ptr(life_);
      tick_ = timer::interval(125, [token, this] {
        ui::dispatcher.post([token, this] {
          if (!token.expired()) set_position(player::bass24_player().position());
        });
      });
    }
  }

  void stop_timer() {
    if (tick_) timer::cancel(*tick_);
    tick_.reset();
  }

  double duration_ = 0;
  int elapsed_ = -1;
  std::optional<std::uint32_t> tick_;
  std::shared_ptr<bool> life_ = std::make_shared<bool>(true);
};

class OrderKey final : public controls::player_bar::TransportButton {
public:
  using Symbol = controls::player_bar::TransportIcon;

  explicit OrderKey(Widget *parent) : TransportButton(Symbol::Repeat, false, parent) {
  }

  void set_random(bool random) {
    set_icon(random ? Symbol::Shuffle : Symbol::Repeat, random);
  }
};

class VolumeKey final : public controls::player_bar::TransportButton {
public:
  using Symbol = controls::player_bar::TransportIcon;

  explicit VolumeKey(Widget *parent) : TransportButton(Symbol::Volume, false, parent) {
  }

  void set_muted(bool muted) {
    muted_ = muted;
    set_icon(muted_ ? Symbol::Muted : Symbol::Volume, open_);
  }

  void set_open(bool open) {
    open_ = open;
    set_muted(muted_);
  }

private:
  bool muted_ = false, open_ = false;
};

} // namespace music

export namespace music {

ui::dsl::Create Glyph(ui::Expression<std::string> name, ui::Expression<bool> active) {
  return ui::dsl::Component<Icon>()
    .property<&Icon::set_symbol>(name)
    .property<&Icon::set_active>(active)
    .take();
}

ui::dsl::Create FavoriteButton(ui::Expression<std::string> mid, std::function<void()> onClick) {
  auto hint = std::make_shared<ui::Property<std::string>>("加入我喜欢");
  return ui::dsl::Component<RoundAction>(RoundAction::Kind::Heart, hint)
    .property<&RoundAction::set_mid>(mid)
    .tooltip(*hint)
    .configure([onClick = std::move(onClick)](RoundAction &button) {
      button.action = onClick;
    })
    .take();
}

ui::dsl::Create RefreshButton(ui::Expression<bool> busy, std::function<void()> onClick) {
  auto hint = std::make_shared<ui::Property<std::string>>("刷新");
  return ui::dsl::Component<RoundAction>(RoundAction::Kind::Refresh, hint)
    .property<&RoundAction::set_busy>(busy)
    .tooltip(*hint)
    .configure([onClick = std::move(onClick)](RoundAction &button) {
      button.action = onClick;
    })
    .take();
}

ui::dsl::Create Thumbnail(ui::Expression<std::string> mid) {
  return ui::dsl::Component<Sleeve>().property<&Sleeve::set_key>(mid).take();
}

ui::dsl::Create SwipeCover(
  ui::Expression<std::string> mid,
  std::function<void()> onClick,
  std::function<void()> onPrevious,
  std::function<void()> onNext
) {
  auto actions =
    std::make_shared<CoverActions>(std::move(onClick), std::move(onPrevious), std::move(onNext));
  return ui::dsl::Component<Sleeve>(std::move(actions)).property<&Sleeve::set_key>(mid).take();
}

ui::dsl::Create NowCover() {
  return ui::dsl::Component<Sleeve>().property<&Sleeve::show_image>(library().artwork).take();
}

ui::dsl::Create Collapse(std::function<void()> onClick) {
  return ui::dsl::Component<CollapseButton>()
    .on<&CollapseButton::clicked>(std::move(onClick))
    .take();
}

ui::dsl::Create TitleAvatar() {
  return ui::dsl::Avatar(28.f, 2.f)
    .fallback("音")
    .source(store::user_profile_store->avatar_image)
    .take();
}

ui::dsl::Create LoginCode() {
  return ui::dsl::Image().source(library().login.qr).take();
}

ui::dsl::Create ProfilePhoto() {
  return ui::dsl::Avatar(90.f, 2.f)
    .source(store::user_profile_store->avatar_image)
    .fallback("音")
    .take();
}

ui::dsl::Create PlayButton(
  ui::Expression<bool> playing,
  ui::Expression<bool> loading,
  ui::Expression<bool> large,
  std::function<void()> onClick
) {
  return ui::dsl::Component<PlayKey>()
    .property<&PlayKey::set_playing>(playing)
    .property<&PlayKey::set_loading>(loading)
    .property<&PlayKey::set_large>(large)
    .on<&PlayKey::clicked>(std::move(onClick))
    .take();
}

ui::dsl::Create SkipButton(
  ui::Expression<bool> previous,
  ui::Expression<bool> large,
  std::function<void()> onClick
) {
  return ui::dsl::Component<SkipKey>()
    .property<&SkipKey::set_previous>(previous)
    .property<&SkipKey::set_large>(large)
    .on<&SkipKey::clicked>(std::move(onClick))
    .take();
}

ui::dsl::Create SeekBar() {
  return ui::dsl::Component<Timeline>().take();
}

ui::dsl::Create OrderButton(ui::Expression<bool> random, std::function<void()> onClick) {
  return ui::dsl::Component<OrderKey>()
    .property<&OrderKey::set_random>(random)
    .on<&OrderKey::clicked>(std::move(onClick))
    .take();
}

ui::dsl::Create
VolumeButton(ui::Expression<bool> muted, ui::Expression<bool> open, std::function<void()> onClick) {
  return ui::dsl::Component<VolumeKey>()
    .property<&VolumeKey::set_muted>(muted)
    .property<&VolumeKey::set_open>(open)
    .on<&VolumeKey::clicked>(std::move(onClick))
    .take();
}

ui::dsl::Create VolumeSlider() {
  using controls::player_bar::PlayerSlider;
  auto &audio = player::bass24_player();
  return ui::dsl::Component<PlayerSlider>(PlayerSlider::Mode::Volume)
    .on<&PlayerSlider::value_changed, &player::AudioPlayer::set_volume>(&audio)
    .configure([&audio](PlayerSlider &slider) {
      slider.set_value(audio.volume());
      slider.connect<&PlayerSlider::set_value>(audio.volume_changed);
    })
    .take();
}

} // namespace music
