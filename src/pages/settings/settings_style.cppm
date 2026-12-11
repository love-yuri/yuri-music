//
// Created by yuri on 2026/12/11.
//

export module pages:settings_style;

import std;
import yuri.skia;
import yuri.ui;

using namespace skia;
using namespace ui::layout;
using namespace ui::theme;
using ui::Widget;
using namespace ui::components;

/** 设置界面共用的度量、颜色和字号，设置页及其子面板只从这里取值。 */
export namespace pages::settings_style {

inline constexpr float kColumnWidth = 600.0f; // 内容列的最大宽度
inline constexpr float kPageInset = 32.0f;    // 页面左右留白
inline constexpr float kPageTop = 28.0f;      // 页面上下留白
inline constexpr float kGroupSpacing = 24.0f; // 标题与分区、相邻分区之间的间距
inline constexpr float kHeaderSpacing = 8.0f; // 分区标题与列表的间距
inline constexpr float kRowInset = 16.0f;     // 行内左右留白
inline constexpr float kRowPadding = 12.0f;   // 行内上下留白
inline constexpr float kRowSpacing = 14.0f;   // 行内相邻元素的间距
inline constexpr float kLineSpacing = 2.0f;   // 标题与辅助文字的行间距
inline constexpr float kButtonInset = 14.0f;  // 行尾按钮的左右留白
inline constexpr float kButtonPadding = 6.0f; // 行尾按钮的上下留白
inline constexpr float kControlRadius = 8.0f; // 行尾按钮圆角
inline constexpr float kAvatarSize = 56.0f;   // 账号头像直径
inline constexpr float kTileSize = 36.0f;     // 行首图标块边长
inline constexpr float kTileRadius = 10.0f;   // 行首图标块圆角
inline constexpr float kTitleSize = 26.0f;    // 页面标题字号
inline constexpr float kNameSize = 17.0f;     // 昵称和面板标题字号
inline constexpr float kRowTitleSize = 15.0f; // 行标题字号
inline constexpr float kBodySize = 13.0f;     // 辅助文字和按钮字号
inline constexpr float kHeaderSize = 12.0f;   // 分区标题字号

inline constexpr float kQrPanelSize = 184.0f;   // 二维码底板边长
inline constexpr float kQrQuietZone = 12.0f;    // 二维码底板内的留白
inline constexpr float kQrSpacing = 20.0f;      // 二维码、文字与返回按钮之间的间距
inline constexpr float kQrInlineWidth = 500.0f; // 内容列达到此宽度时二维码与文字并排

inline constexpr SkColor kSeparator = ColorFromARGB(153, 217, 225, 235); // 列表内分隔线颜色
inline constexpr SkColor kCardEdge = ColorFromARGB(140, 255, 255, 255);  // 列表边缘的高光颜色
inline constexpr SkColor kTileColor = ColorFromARGB(255, 42, 140, 233);  // 性能监测图标块颜色

} // namespace pages::settings_style

export namespace pages {

/** 使用半粗字重的单行文字，靠字重与正文拉开层级的标题。 */
class StrongLabel final : public Widget {
public:
  /**
   * 创建半粗文字。
   * @param text 初始文字
   * @param parent 父控件
   */
  explicit StrongLabel(std::string_view text, Widget *parent = nullptr);

  /**
   * 设置字号。
   * @param size 字号
   */
  void set_font_size(float size);

  /**
   * 设置文字颜色。
   * @param color 文字颜色
   */
  void set_color(SkColor color);

  /**
   * 设置文字。
   * @param text 新文字
   */
  void set_text(std::string_view text);

  /**
   * 设置文字在控件内的对齐方式。
   * @param alignment 内容对齐方式
   */
  void set_context_alignment(Alignment alignment);

  /**
   * 绘制文字。
   * @param canvas 目标画布
   */
  void paint(SkCanvas *canvas) override;

  /** 更新文字的绘制区域。 */
  void layout_children() override;

protected:
  /** 测量原始文字的尺寸。 */
  [[nodiscard]] SkSize measure_content() const override;

private:
  ui::render::RenderText text_; // 文字节点
};

/** 在实色圆角底上居中绘制 SVG 图标的行首图标块。 */
class IconTile final : public Widget {
public:
  /**
   * 创建图标块。
   * @param icon SVG 图标路径
   * @param color 底色
   * @param parent 父控件
   */
  explicit IconTile(std::string_view icon, SkColor color, Widget *parent = nullptr);

  /**
   * 绘制底色和图标。
   * @param canvas 目标画布
   */
  void paint(SkCanvas *canvas) override;

  /** 更新图标的绘制区域。 */
  void layout_children() override;

private:
  SkColor color_;              // 底色
  ui::render::RenderSvg icon_; // 居中绘制的 SVG 图标
};

/**
 * 把按钮设置为行尾操作按钮的紧凑样式，并让它在行内空间不足时保持文字完整。
 * @param button 目标按钮
 * @param theme 主题令牌来源
 * @param prominent 是否使用主操作样式
 */
void style_accessory_button(Button &button, const Theme &theme, bool prominent);

/**
 * 绘制列表内的分隔线，左侧缩进行内留白，并对齐设备像素。
 * @param canvas 目标画布
 * @param y 分隔线在控件内的纵坐标
 * @param width 控件宽度
 */
void draw_separator(SkCanvas *canvas, float y, float width);

} // namespace pages

/**
 * 取半粗字体，半粗字体文件缺失时退回默认字体。
 * @return 半粗字体
 */
SkFont semi_bold_font() {
  return font::bold_font.getTypeface() ? font::bold_font : font::default_font;
}

/**
 * 生成行尾操作按钮在四种交互状态下的样式。
 * @param theme 主题令牌来源
 * @param prominent 是否使用主操作样式
 * @return 按钮各个交互状态的样式
 */
ButtonStyles accessory_button_styles(const Theme &theme, const bool prominent) {
  const auto variant = prominent ? ButtonVariant::Primary : ButtonVariant::Default;
  auto styles = make_button_styles(variant, theme);
  for (auto *const style : { &styles.normal, &styles.hovered, &styles.pressed, &styles.disabled }) {
    style->padding =
      Insets(pages::settings_style::kButtonInset, pages::settings_style::kButtonPadding);
    style->radius = pages::settings_style::kControlRadius;
    style->font_size = pages::settings_style::kBodySize;
  }
  return styles;
}

void pages::style_accessory_button(Button &button, const Theme &theme, const bool prominent) {
  button.set_style(accessory_button_styles(theme, prominent));
  // 窄窗口下优先压缩旁边的说明文字，按钮不收缩，文字不会被省略
  button.set_min_width(button.desired_size().width());
}

void pages::draw_separator(SkCanvas *canvas, const float y, const float width) {
  auto top = y;
  auto left = settings_style::kRowInset;
  auto right = width;
  const auto matrix = canvas->getLocalToDeviceAs3x3();
  if (matrix.isTranslate()) {
    // 合入父控件的小数偏移后吸附到设备像素，分隔线保持一像素清晰
    const auto dx = matrix.getTranslateX();
    const auto dy = matrix.getTranslateY();
    top = std::round(y + dy) - dy;
    left = std::round(left + dx) - dx;
    right = std::round(right + dx) - dx;
  }
  canvas->drawRect(
    SkRect::MakeLTRB(left, top, right, top + 1.0f),
    ui::render::PaintDesc { .color = settings_style::kSeparator }
  );
}

pages::StrongLabel::StrongLabel(const std::string_view text, Widget *parent) :
  Widget(parent), text_(text) {
  text_.set_font(semi_bold_font());
  text_.set_alignment(Alignment::CenterLeft);
}

void pages::StrongLabel::set_font_size(const float size) {
  text_.set_font_size(size);
  mark_layout_dirty();
}

void pages::StrongLabel::set_color(const SkColor color) {
  text_.set_color(color);
  request_repaint();
}

void pages::StrongLabel::set_text(const std::string_view text) {
  text_.set_text(text);
  mark_layout_dirty();
}

void pages::StrongLabel::set_context_alignment(const Alignment alignment) {
  text_.set_alignment(alignment);
}

void pages::StrongLabel::paint(SkCanvas *canvas) {
  text_.draw(canvas);
}

void pages::StrongLabel::layout_children() {
  text_.update(local_bounds());
}

SkSize pages::StrongLabel::measure_content() const {
  return text_.measure_text();
}

pages::IconTile::IconTile(const std::string_view icon, const SkColor color, Widget *parent) :
  Widget(parent), color_(color), icon_(icon) {
  set_fixed_size(settings_style::kTileSize, settings_style::kTileSize);
  icon_.set_alignment(Alignment::Center);
}

void pages::IconTile::paint(SkCanvas *canvas) {
  canvas->drawRoundRect(
    local_bounds(),
    settings_style::kTileRadius,
    settings_style::kTileRadius,
    ui::render::PaintDesc { .color = color_ }
  );
  icon_.draw(canvas);
}

void pages::IconTile::layout_children() {
  icon_.update(local_bounds());
}
