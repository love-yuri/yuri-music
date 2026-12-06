export module pages:profile_qr;

import yuri.ui;
import yuri.ui.dsl;
import yuri.core;
import qq_music_api;
import store;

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
  Button *back_;            // 返回资料卡
  Widget *qr_stack_widget_; // 二维码状态panel
  Image *qr_code_;          // 二维码图片
  Label* tip_label_;        // 状态提示label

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
          dsl::Stack().ref(qr_stack_widget_).children(
            dsl::Label("二维码")
              .size(14)
              .color(colors.text_muted)
              .content_align(Alignment::Center)
              .align(Alignment::Center),
            dsl::Image().ref(qr_code_)
          )
        ),
      dsl::Label("请使用手机 QQ 扫一扫").ref(tip_label_).size(14).color(colors.text_muted).center(),
      dsl::Button("返回").ref(back_).width(80).hcenter()
    )
    .mount(this);

  thread_manager->addTask([this] {
    using namespace qqmusic_api;
    const auto result = auth::login([this](const auth::QrStatus &status) {
      tip_label_->set_text(status.message);
      if (status.state == auth::QrState::Done) {
        store::save_login_cookie(status.cookie);
        store::save_login_cookie(status.cookie);
      }
    });
    qr_code_->load_from_data(result.image.data(), result.image.size());
    void(qr_stack_widget_->layout<StackLayout>()->show(*qr_code_));
  });
}

Button &pages::ProfileQr::back_button() const {
  return *back_;
}
