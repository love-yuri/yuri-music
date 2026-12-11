export module pages:profile_qr;

import std;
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

  /** 等待二维码请求并停止扫码轮询。 */
  ~ProfileQr() override;

  /** 获取返回账号设置的按钮。 */
  [[nodiscard]] Button &back_button() const;

  /** 获取新的登录二维码。 */
  void start_login();

private:
  /** 构建扫码面板。 */
  void setup_ui();

  Button *back_;                 // 返回账号设置
  Widget *qr_stack_widget_;      // 二维码切换容器
  Image *qr_code_;               // 二维码图片
  Label *tip_label_;             // 状态提示
  std::future<void> login_task_; // 获取二维码的后台任务
};

} // namespace pages

pages::ProfileQr::ProfileQr(Widget *parent) : Widget(parent) {
  setup_ui();
}

pages::ProfileQr::~ProfileQr() {
  if (login_task_.valid()) {
    login_task_.wait();
    qqmusic_api::auth::cancel();
  }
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
          dsl::Stack()
            .ref(qr_stack_widget_)
            .children(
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
}

void pages::ProfileQr::start_login() {
  if (
    login_task_.valid()
    && login_task_.wait_for(std::chrono::seconds::zero()) != std::future_status::ready
  ) {
    return;
  }

  tip_label_->set_text("请使用手机 QQ 扫一扫");
  auto *const stack = qr_stack_widget_->layout<StackLayout>();
  void(stack->show(*qr_stack_widget_->children().front()));
  login_task_ = thread_manager->addTask([this, stack] {
    using namespace qqmusic_api;
    const auto result = auth::login([this](const auth::QrStatus &status) {
      tip_label_->set_text(status.message);
      if (status.state == auth::QrState::Done) {
        if (store::user_profile_store->reset_cookie(status.cookie)) {
          NotificationService::service().notify("已登录 QQ 音乐", NotificationType::Success);
          back_->clicked.emit();
        } else {
          tip_label_->set_text("保存登录状态失败，请返回重试");
        }
      }
    });
    if (!result.success) {
      tip_label_->set_text(result.message);
      return;
    }
    qr_code_->load_from_data(result.image.data(), result.image.size());
    void(stack->show(*qr_code_));
  });
}

Button &pages::ProfileQr::back_button() const {
  return *back_;
}

/**
 * 创建登录有效期区块的自定义节点。
 * @return 自定义节点
 */
export ui::dsl::Custom Profile_qr() {
  return ui::dsl::custom([](Widget &parent) {
    return new pages::ProfileQr(&parent);
  });
}