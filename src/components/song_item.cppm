//
// Created by yuri on 2026/4/8.
//
export module components:song_item;

import std;
import yuri.ui;
import yuri.core;
import yuri.graphics;
import qq_music_api;
import models;

using namespace yuri;

using namespace ui::render;
using namespace ui::layout;
using ui::Widget;
using ui::MouseButton;
using ui::MouseWidget;
using namespace ui::components;
using namespace ui::animation;
using namespace ui::algorithm;
using namespace graphics;

// 颜色常量
constexpr Color kMutedColor = from_argb(132, 54, 65, 82);          // 次要文字（序号、时长）
constexpr Color kArtistColor = from_argb(154, 65, 78, 96);         // 歌手名
constexpr Color kCoverColor = from_argb(255, 224, 231, 238);       // 封面占位色
constexpr Color kHoverBgColor = from_argb(96, 255, 255, 255);      // 悬浮背景
constexpr Color kPressBgColor = from_argb(154, 248, 250, 252);     // 按下背景
constexpr Color kPlayingBgColor = from_argb(70, 255, 236, 242);    // 播放中背景
constexpr Color kPlayingAccentColor = from_argb(255, 218, 52, 92); // 播放中强调色
constexpr Color kActionBtnColor = from_argb(132, 42, 52, 68);      // 操作按钮（心形、更多）
constexpr Color kLikedColor = from_argb(255, 226, 47, 88);         // 已喜欢（心形填充）
constexpr Color kSelectedBgColor = from_argb(118, 255, 255, 255);  // 选中背景
constexpr Color kSongTitleColor = from_argb(255, 24, 31, 42);      // 歌曲标题

// --- 布局常量 ---
static constexpr int kCoverGetSize = 300;         // 封面请求尺寸
static constexpr float kCoverSize = 50.0f;        // 封面尺寸
static constexpr float kCoverRadius = 10.0f;      // 封面圆角
static constexpr float kRowHeight = 68.0f;        // 行高
static constexpr float kPadH = 10.0f;             // 左右内边距
static constexpr float kIndexWidth = 28.0f;       // 序号区宽度
static constexpr float kGap = 12.0f;              // 元素间距
static constexpr float kColumnGap = 28.0f;        // 歌曲信息与专辑间距
static constexpr float kSongInfoRatio = 0.52f;    // 歌曲信息区占比
static constexpr float kDurationWidth = 48.0f;    // 时长区宽度
static constexpr float kActionWidth = 72.0f;      // 操作按钮区宽度
static constexpr float kActionRightInset = 32.0f; // 操作区距离滚动条的安全间距
static constexpr float kHoverRightInset = 18.0f;  // 行 hover 背景右侧留白，避免贴到滚动条
static constexpr std::uint64_t kDoubleClickThresholdUs = 400'000; // 400ms 双击阈值

/**
 * 创建心形路径。
 * @param cx 中心横坐标
 * @param cy 中心纵坐标
 * @param size 心形的宽高
 * @return 心形路径
 */
Path make_heart_path(float cx, float cy, float size);

export namespace components {

/**
 * 歌曲行组件：序号 + 封面色块 + 歌曲名/歌手 + 时长 + 操作按钮
 *
 * 动画模型：每个交互状态拥有独立的 float 进度通道 [0,1]，
 * 互不干扰，在 paint() 中按层叠加合成最终背景色。
 *
 *   base(playing/transparent) → select 层 → hover 层 → press 层
 */
class SongItem : public MouseWidget {
public:
  /** 创建歌曲行组件 */
  SongItem(int index, const SongInfo &info, bool is_playing = false, Widget *parent = nullptr);

  /**
   * 布局child
   */
  void layout_children() override;

  /**
   * 绘制自身
   */
  void paint(Canvas *canvas) override;

  /** 设置是否选中 */
  void setSelected(bool value);

  /** 是否选中 */
  [[nodiscard]] bool isSelected() const {
    return selected_;
  }

  /** 获取歌曲信息 */
  [[nodiscard]] const SongInfo &info() const {
    return info_;
  }

  Signal<SongItem *> doubleClicked;        // 双击信号
  Signal<SongItem *> contextMenuRequested; // 上下文菜单请求信号

protected:
  /** 鼠标悬浮进入 */
  void on_mouse_enter(float x, float y) override;

  /** 鼠标悬浮离开 */
  void on_mouse_leave(float x, float y) override;

  /** 鼠标移动 */
  bool on_mouse_move(float x, float y) override;

  /** 鼠标按下 */
  bool on_mouse_press(MouseButton button, float x, float y) override;

  /** 鼠标松开 */
  bool on_mouse_release(MouseButton button, float x, float y) override;

private:
  /** 根据各动画通道合成最终背景色 */
  [[nodiscard]] Color computeBackgroundColor() const noexcept;

  /** 判断鼠标是否悬浮在心形按钮上 */
  [[nodiscard]] bool isOverHeart(float x, float y) const;

  /** 判断鼠标是否悬浮在更多按钮上 */
  [[nodiscard]] bool isOverMore(float x, float y) const;

  /**
   * 按指针位置切换指针形状：心形和更多按钮上是手形，其余位置沿用外层。
   * @param x 鼠标本地横坐标
   * @param y 鼠标本地纵坐标
   */
  void update_cursor_at(float x, float y);

  /**
   * 设置喜欢按钮弹性动画进度。
   * @param t 动画进度
   */
  void setLikeT(float t) noexcept;

  /** 异步加载专辑封面 */
  void loadCoverImage();

  /** 绘制专辑封面 */
  bool drawCoverImage(Canvas *canvas) const;

  // --- 渲染节点 ---
  RenderText index_text;                                      // 序号
  RenderBackground cover_bg {};                               // 封面背景
  RenderSvg cover_svg { "resources/svg/play.svg" };           // 封面 SVG
  float cover_radius = kCoverRadius;                          // 封面圆角
  RenderText title_text;                                      // 标题
  RenderText artist_text;                                     // 歌手
  RenderText album_text;                                      // 专辑名
  RenderText duration_text;                                   // 时长
  RenderBackground hover_bg {};                               // 行背景（覆盖整行）
  float hover_radius = 12.0f;                                 // 行背景圆角
  SongInfo info_;                                             // 歌曲信息
  Color cover_color = kCoverColor;                            // 封面主色
  ImagePtr cover_image;                                       // 专辑封面图片，只在 UI 线程读写
  std::shared_ptr<bool> lifetime_ = std::make_shared<bool>(); // 延迟任务使用的控件存活标记

  // --- 交互状态 ---
  bool is_playing = false; // 是否播放中

  bool pressed_heart = false;        // 本次左键是否在收藏按钮上按下
  bool pressed_more = false;         // 本次左键是否在更多按钮上按下
  bool selected_ = false;            // 是否被选中
  std::uint64_t last_click_time = 0; // 上次点击时间

  // --- 动画进度（独立通道，互不干扰） ---
  float hover_t = 0.0f;  // 悬浮渐入 [0,1]
  float press_t = 0.0f;  // 按下效果 [0,1]
  float select_t = 0.0f; // 选中渐入 [0,1]
  float action_t = 0.0f; // 操作按钮透明度 [0,1]
  float like_t = 0.0f;   // 喜欢按钮弹性反馈
};

SongItem::SongItem(const int index, const SongInfo &info, const bool is_playing, Widget *parent) :
  MouseWidget(parent), index_text(std::to_string(index + 1)), title_text(info.title),
  artist_text(info.artist), album_text(info.album_name), duration_text(info.duration_text()),
  info_(std::move(info)), is_playing(is_playing) {
  constexpr Color palette[] = {
    from_argb(255, 255, 99, 132), from_argb(255, 42, 140, 233),  from_argb(255, 16, 178, 180),
    from_argb(255, 245, 155, 54), from_argb(255, 128, 111, 232),
  };
  cover_color = palette[static_cast<std::size_t>(index) % std::size(palette)];

  // 序号
  index_text.set_font_size(12.5f);
  index_text.set_color(is_playing ? kPlayingAccentColor : kMutedColor);
  index_text.set_alignment(Alignment::CenterRight);

  // 封面色块
  cover_bg.set_color(cover_color);
  cover_bg.radius = &cover_radius;

  // 封面播放图标
  cover_svg.set_alignment(Alignment::Center);

  // 标题
  title_text.set_font_size(14);
  title_text.set_color(is_playing ? kPlayingAccentColor : kSongTitleColor);
  title_text.set_alignment(Alignment::TopLeft);

  // 歌手
  artist_text.set_font_size(12.5f);
  artist_text.set_color(kArtistColor);
  artist_text.set_alignment(Alignment::TopLeft);

  // 专辑
  album_text.set_font_size(12.5f);
  album_text.set_color(kMutedColor);
  album_text.set_alignment(Alignment::CenterLeft);

  // 时长
  duration_text.set_font_size(12.5f);
  duration_text.set_color(kMutedColor);
  duration_text.set_alignment(Alignment::CenterRight);

  // 行背景
  hover_bg.radius = &hover_radius;

  // 固定高度
  set_fixed_height(kRowHeight);

  // 加载歌曲图片
  loadCoverImage();
}

void SongItem::loadCoverImage() {
  if (info_.album_mid.empty()) {
    return;
  }

  // 下载和解码在后台线程完成；控件只在 UI 线程访问，行已销毁时迟到的封面直接丢弃
  const auto album_mid = info_.album_mid;
  thread_manager->addTask([this, lifetime = std::weak_ptr(lifetime_), album_mid] {
    const auto image_url = qqmusic_api::album::get_album_cover(kCoverGetSize, album_mid);
    const auto image_data = curl::get(image_url);
    if (!image_data || lifetime.expired()) return;
    auto image = graphics::Image::from_encoded(*image_data);
    ui::dispatcher.post([this, lifetime, image = std::move(image)]() mutable {
      if (lifetime.expired()) {
        return;
      }
      cover_image = std::move(image);
      request_repaint();
    });
  });
}

bool SongItem::drawCoverImage(Canvas *canvas) const {
  if (!cover_image) {
    return false;
  }

  constexpr float cover_x = kPadH + kIndexWidth + kGap;
  constexpr float cover_y = (kRowHeight - kCoverSize) * 0.5f;
  constexpr auto cover_rect = Rect::make_xywh(cover_x, cover_y, kCoverSize, kCoverSize);
  constexpr float radius = kCoverRadius;

  canvas->save();
  canvas->clip_rrect(RRect::make_rect_xy(cover_rect, radius, radius));
  canvas->draw_image_rect(cover_image, cover_rect);
  canvas->restore();
  return true;
}

Color SongItem::computeBackgroundColor() const noexcept {
  // 底层：播放中背景，否则透明
  Color bg = is_playing ? kPlayingBgColor : colors::transparent;
  // 选中层
  if (select_t > 0.0f) {
    bg = lerp(bg, kSelectedBgColor, select_t);
  }
  // 悬浮层
  if (hover_t > 0.0f) {
    bg = lerp(bg, kHoverBgColor, hover_t);
  }
  // 按下层（最顶层）
  if (press_t > 0.0f) {
    bg = lerp(bg, kPressBgColor, press_t);
  }
  return bg;
}

void SongItem::on_mouse_enter(const float x, const float y) {
  // 指针直接落在行上时可能没有移动事件，按进入的位置同步一次指针形状
  update_cursor_at(x, y);
  // 悬浮背景渐入
  start_animation(hover_t, 1.0f, 200.0f, &hover_t, CubicBezier::EaseOut());
  // 操作按钮淡入
  start_animation(action_t, 1.0f, 200.0f, &action_t, CubicBezier::EaseOut());
}

void SongItem::on_mouse_leave(float, float) {
  // 悬浮背景渐出（比渐入稍慢，体感更柔和）
  start_animation(hover_t, 0.0f, 280.0f, &hover_t, CubicBezier::EaseOut());
  // 按下效果归零
  if (press_t > 0.0f) {
    start_animation(press_t, 0.0f, 150.0f, &press_t, CubicBezier::EaseOut());
  }
  // 操作按钮淡出
  start_animation(action_t, 0.0f, 200.0f, &action_t, CubicBezier::EaseOut());
}

bool SongItem::on_mouse_press(const MouseButton button, const float x, const float y) {
  if (button == MouseButton::Right) {
    contextMenuRequested.emit(this);
    return true;
  }
  if (button != MouseButton::Left) {
    return false;
  }

  pressed_heart = isOverHeart(x, y);
  pressed_more = isOverMore(x, y);
  // 按下效果快速响应
  start_animation(press_t, 1.0f, 80.0f, &press_t, CubicBezier::EaseOut());
  return true;
}

bool SongItem::on_mouse_release(const MouseButton button, const float x, const float y) {
  if (button != MouseButton::Left) {
    return false;
  }
  // 按下效果释放
  start_animation(press_t, 0.0f, 160.0f, &press_t, CubicBezier::EaseOut());

  const bool over_heart = isOverHeart(x, y);
  const bool over_more = isOverMore(x, y);
  if (
    !is_hovered() || !visible() || !local_bounds().contains(x, y) || over_heart != pressed_heart
    || over_more != pressed_more
  ) {
    last_click_time = 0;
    return true;
  }

  if (over_heart) {
    last_click_time = 0;
    info_.liked = !info_.liked;
    like_t = 1.0f;
    start_animation<&SongItem::setLikeT>(like_t, 0.0f, 260.0f, CubicBezier::EaseOut());
    return true;
  }
  if (over_more) {
    last_click_time = 0;
    return true;
  }

  const auto now = profiling::frame_clock.now;
  const auto previous = std::exchange(last_click_time, now);
  if (previous != 0 && now - previous < kDoubleClickThresholdUs) {
    // 双击：选中当前项并发射信号
    last_click_time = 0;
    if (!selected_) {
      doubleClicked.emit(this);
    }
  }
  return true;
}

bool SongItem::on_mouse_move(const float x, const float y) {
  update_cursor_at(x, y);
  return false;
}

void SongItem::update_cursor_at(const float x, const float y) {
  set_cursor(
    isOverHeart(x, y) || isOverMore(x, y) ? std::optional(ui::CursorShape::Hand) : std::nullopt
  );
}

void SongItem::setSelected(const bool value) {
  if (selected_ == value) return;
  selected_ = value;
  start_animation(select_t, value ? 1.0f : 0.0f, 250.0f, &select_t, CubicBezier::EaseOut());
}

void SongItem::setLikeT(const float t) noexcept {
  like_t = t;
}

bool SongItem::isOverHeart(const float x, const float y) const {
  const float heart_cx = width() - kActionRightInset - 52.0f;
  constexpr float btn_cy = kRowHeight * 0.5f;
  const float dx = x - heart_cx;
  const float dy = y - btn_cy;
  return dx * dx + dy * dy < 16.0f * 16.0f;
}

bool SongItem::isOverMore(float x, float y) const {
  const float dots_cx = width() - kActionRightInset - 22.0f;
  constexpr float btn_cy = kRowHeight * 0.5f;
  const float dx = x - dots_cx;
  const float dy = y - btn_cy;
  return dx * dx + dy * dy < 16.0f * 16.0f;
}

void SongItem::layout_children() {
  const auto rect = local_bounds();

  // 行背景
  hover_bg.update(
    Rect::make_xywh(0.0f, 0.0f, std::max(0.0f, rect.width() - kHoverRightInset), rect.height())
  );

  // 序号区
  index_text.update(Rect::make_xywh(kPadH, 0, kIndexWidth, rect.height()));

  // 封面：序号右边间隔 kGap，垂直居中
  constexpr float cover_x = kPadH + kIndexWidth + kGap;
  constexpr float cover_y = (kRowHeight - kCoverSize) * 0.5f;
  constexpr auto cover_rect = Rect::make_xywh(cover_x, cover_y, kCoverSize, kCoverSize);
  cover_bg.update(cover_rect);
  cover_svg.update(cover_rect);

  // 操作按钮区
  const float action_x = rect.width() - kActionRightInset - kActionWidth;

  // 文字区：封面右边间隔 kGap
  constexpr float text_x = cover_x + kCoverSize + kGap;

  // 时长：操作按钮区左侧
  constexpr float duration_w = kDurationWidth;
  const float duration_x = action_x - duration_w;
  const float content_w = std::max(0.0f, duration_x - kGap - text_x);
  const float song_info_w = std::max(0.0f, content_w * kSongInfoRatio - kColumnGap);
  const float album_x = text_x + song_info_w + kColumnGap;
  const float album_w = std::max(0.0f, duration_x - kGap - album_x);

  // 标题/歌手：围绕行高中心分布
  constexpr float kTitleHeight = 19.0f;
  constexpr float kArtistHeight = 17.0f;
  constexpr float kTextGap = 5.0f;
  constexpr float kTextBlockHeight = kTitleHeight + kTextGap + kArtistHeight;
  constexpr float kTitleY = (kRowHeight - kTextBlockHeight) * 0.5f;
  title_text.update(Rect::make_xywh(text_x, kTitleY, song_info_w, kTitleHeight));
  album_text.update(Rect::make_xywh(album_x, 0.0f, album_w, rect.height()));

  // 歌手：标题下方
  constexpr float kArtistY = kTitleY + kTitleHeight + kTextGap;
  artist_text.update(Rect::make_xywh(text_x, kArtistY, song_info_w, kArtistHeight));
  duration_text.update(Rect::make_xywh(duration_x, 0, duration_w, rect.height()));
}

void SongItem::paint(Canvas *canvas) {
  canvas->save();
  const float press_scale = 1.0f - press_t * 0.01f;

  canvas->save();
  canvas->translate(width() * 0.5f, kRowHeight * 0.5f);
  canvas->scale(press_scale, press_scale);
  canvas->translate(-width() * 0.5f, -kRowHeight * 0.5f);

  // 合成背景色并渲染
  hover_bg.set_color(computeBackgroundColor());
  hover_bg.draw(canvas);

  if (hover_t > 0.01f || select_t > 0.01f) {
    constexpr float sigma = 6.0f;
    const auto glow_rect = local_bounds().make_inset(8.0f, 8.0f).make_offset(0, 3.0f);
    const auto layer_bounds = glow_rect.make_outset(sigma * 3.0f, sigma * 3.0f);
    Paint glow_layer;
    glow_layer.set_blur_sigma(sigma);
    Paint glow;
    glow.set_color(
      from_argb(static_cast<Channel>(10.0f * std::max(hover_t, select_t)), 18, 28, 44)
    );
    canvas->save_layer(&layer_bounds, &glow_layer);
    canvas->draw_round_rect(glow_rect, hover_radius, hover_radius, glow);
    canvas->restore();
  }

  cover_bg.draw(canvas);

  if (!drawCoverImage(canvas)) {
    Paint coverShine;
    coverShine.set_color(from_argb(52, 255, 255, 255));
    constexpr float cover_x = kPadH + kIndexWidth + kGap;
    constexpr float cover_y = (kRowHeight - kCoverSize) * 0.5f;
    canvas->draw_round_rect(
      Rect::make_xywh(cover_x + 2.0f, cover_y + 2.0f, kCoverSize - 4.0f, kCoverSize * 0.42f),
      kCoverRadius - 2.0f,
      kCoverRadius - 2.0f,
      coverShine
    );
    cover_svg.draw(canvas);
  }
  canvas->restore();

  index_text.draw(canvas);
  title_text.draw(canvas);
  album_text.draw(canvas);
  artist_text.draw(canvas);
  duration_text.draw(canvas);

  // 操作按钮：基于 action_t 控制透明度
  if (!title_text.text().empty()) {
    const float content_w = width();
    constexpr float btn_cy = kRowHeight * 0.5f;

    // 喜欢按钮（心形）：liked 时始终可见，否则跟随 action_t
    const float heart_cx = content_w - kActionRightInset - 52.0f;
    Paint heart_paint;
    heart_paint.set_style(PaintStyle::Fill);
    heart_paint.set_color(info_.liked ? kLikedColor : kActionBtnColor);
    heart_paint.set_alpha_f(info_.liked ? 1.0f : action_t);
    canvas->save();
    const float heart_scale = 1.0f + like_t * 0.16f;
    canvas->translate(heart_cx, btn_cy);
    canvas->scale(heart_scale, heart_scale);
    canvas->translate(-heart_cx, -btn_cy);
    canvas->draw_path(make_heart_path(heart_cx, btn_cy, 12.0f), heart_paint);
    canvas->restore();

    // 更多按钮（省略号）：仅 hover 时可见
    if (action_t > 0.01f) {
      const float dots_cx = content_w - kActionRightInset - 22.0f;
      Paint dots_paint;
      dots_paint.set_color(kActionBtnColor);
      dots_paint.set_alpha_f(action_t);
      canvas->draw_circle(dots_cx - 7.0f, btn_cy, 2.0f, dots_paint);
      canvas->draw_circle(dots_cx, btn_cy, 2.0f, dots_paint);
      canvas->draw_circle(dots_cx + 7.0f, btn_cy, 2.0f, dots_paint);
    }
  }
  canvas->restore();
}

} // namespace components

Path make_heart_path(const float cx, const float cy, const float size) {
  const float w = size;
  const float h = size;
  const float left = cx - w * 0.5f;
  const float top = cy - h * 0.5f;
  PathBuilder builder;
  builder.move_to(cx, top + h);
  builder.cubic_to(cx - w * 0.22f, top + h * 0.79f, left, top + h * 0.61f, left, top + h * 0.39f);
  builder.cubic_to(left, top + h * 0.18f, left + w * 0.14f, top, left + w * 0.32f, top);
  builder.cubic_to(left + w * 0.41f, top, cx, top + h * 0.06f, cx, top + h * 0.14f);
  builder.cubic_to(cx, top + h * 0.06f, left + w * 0.59f, top, left + w * 0.68f, top);
  builder.cubic_to(left + w * 0.86f, top, left + w, top + h * 0.18f, left + w, top + h * 0.39f);
  builder.cubic_to(left + w, top + h * 0.61f, cx + w * 0.22f, top + h * 0.79f, cx, top + h);
  builder.close();
  return builder.detach();
}
