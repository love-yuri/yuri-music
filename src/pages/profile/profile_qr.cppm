export module pages:profile_qr;

import yuri.ui;

using namespace ui::layout;
using namespace ui::widgets;

export namespace pages {

/** 提供二维码占位区、提示文字和操作按钮。 */
class ProfileQr final : public Widget {
public:
  /**
   * 创建扫码面板。
   * @param parent 父控件
   */
  explicit ProfileQr(Widget *parent);

  /** 获取返回资料卡的按钮。 */
  [[nodiscard]] Button &back_button() const;

private:
  Button *back_; // 返回资料卡

  /**
   * 构建扫码面板。
   */
  void setup_ui();
};

} // namespace pages

pages::ProfileQr::ProfileQr(Widget *parent) : Widget(parent) {
  setup_ui();
}

void pages::ProfileQr::setup_ui() {
  namespace dsl = ui::dsl;
  const auto &colors = ui::theme::theme().colors;

  dsl::VBox(Alignment::Top)
    .spacing(16.f)
    .children(
      dsl::Label("QQ 音乐扫码登录").role(LabelRole::Title).content_align(Alignment::Center),
      dsl::Border()
        .background(colors.surface_solid)
        .radius(14.f)
        .padding(12.f)
        .hcenter()
        .fixed_size(184.0f, 184.0f)
        .children(
          dsl::Label("二维码")
            .size(14)
            .color(colors.text_muted)
            .content_align(Alignment::Center)
            .align(Alignment::Center)
        ),
      dsl::Label("请使用手机 QQ 扫一扫").size(14).color(colors.text_muted).center(),
      dsl::Button("返回").ref(back_).width(80).hcenter()
    )
    .mount(this);
}


Button &pages::ProfileQr::back_button() const {
  return *back_;
}
