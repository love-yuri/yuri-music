export module pages:profile;

import yuri.ui;
import yuri.ui.dsl;
import :profile_validity;
import :profile_qr;
import yuri.skia.api;
import models;
import std;

using namespace ui::layout;
using namespace ui::widgets;
using namespace ui::theme;



export namespace pages {

/** 组合账号资料卡和扫码面板的个人信息页。 */
class ProfilePage final : public Border {
public:
  /**
   * 创建个人信息页。
   * @param parent 页面容器
   */
  explicit ProfilePage(Widget *parent = nullptr);

private:
  /** 显示扫码面板。 */
  void show_qr_panel() const;

  /** 返回账号资料卡。 */
  void show_account_panel() const;

  Widget *account_;  // 账号资料卡
  ProfileQr *qr_;    // 扫码面板内容
  Label *name_;      // 昵称
  Label *tip_label_; // 提示
  Avatar *avatar_;   // 头像
  Button* log_out_button_; // 退出登录按钮
  Button* qr_login_button_; // 二维码登录按钮
};

} // namespace pages

pages::ProfilePage::ProfilePage(Widget *parent) : Border(parent) {
  using namespace ui::dsl;
  // 实体控件与 DSL 同名，构建函数内以 using 声明隐藏实体类
  using ui::dsl::Avatar;
  using ui::dsl::Border;
  using ui::dsl::Label;

  // 账号资料卡：登录前展示引导信息
  VBox(Alignment::Center)
    .children(
      Border()
        .background(kCard)
        .radius(24)
        .padding(24, 22)
        .width(420)
        .hcenter()
        .ref(account_)
        .children(
          VBox(Alignment::Top)
            .children(
              Label("个人信息").size(22).color(kTitle).content_align(Alignment::Left),
              Avatar(96, 4).ref(avatar_).hcenter().margin_bottom(6).fallback("音").colors(
                0xffe0e7f0, 0xffeaf0f7, kMuted
              ),
              Label("未登录")
                .size(28)
                .color(kTitle)
                .content_align(Alignment::Center)
                .text(store::user_profile_store->nick_name)
                .margin(0, 8),
              Label("登录 QQ 音乐，查看账号资料")
                .text(store::user_profile_store->status_text)
                .size(13)
                .color(kMuted)
                .content_align(Alignment::Center),
              ProfileValidity().margin(0, 12),
              PrimaryButton("QQ 音乐扫码登录")
                .ref(qr_login_button_)
                .height(42)
                .on_click<&ProfilePage::show_qr_panel>(this),
              PrimaryButton("退出登录").ref(log_out_button_).height(42).hidden()
            )
        )
    )
    .mount(this);

  set_background(kPage);

  // 扫码面板与账号资料卡互斥显示，二者挂载在页面根布局下。
  qr_ = new ProfileQr(this);
  qr_->set_visible(false);

  // 连接事件
  connect<&ProfilePage::show_account_panel>(qr_->back_button().clicked);
  connect(store::user_profile_store->user_changed, [this](const User &info) {
    if (store::user_profile_store->logged_in) {
      const auto data = curl::get(info.avatar_url).value();
      const auto image = skia::decodeImage(data);
      avatar_->set_image(std::move(image));
      log_out_button_->set_visible(true);
      qr_login_button_->set_visible(false);
      show_account_panel();
    }
  });

  // reload
  store::user_profile_store->reload();
}

void pages::ProfilePage::show_qr_panel() const {
  account_->set_visible(false);
  qr_->set_visible(true);
}

void pages::ProfilePage::show_account_panel() const {
  qr_->set_visible(false);
  account_->set_visible(true);
}
