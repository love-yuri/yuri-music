export module pages:profile;

import yuri.ui;
import yuri.ui.dsl;
import :profile_validity;
import :profile_qr;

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

  /**
   * 添加页面子控件；页面采用盒布局承载资料卡和扫码面板，不受 Border 单子控件限制。
   * @param widget 非空的子控件指针
   */
  void add_widget(Widget *widget) override;

private:
  /** 显示扫码面板。 */
  void show_qr_panel() const;

  /** 返回账号资料卡。 */
  void show_account_panel() const;

  Widget *account_; // 账号资料卡
  ProfileQr *qr_;   // 扫码面板内容
};

} // namespace pages

void pages::ProfilePage::add_widget(Widget *widget) {
  Widget::add_widget(widget);
}

pages::ProfilePage::ProfilePage(Widget *parent) : Border(parent) {
  using namespace ui::dsl;
  // 实体控件与 DSL 同名，构建函数内以 using 声明隐藏实体类
  using ui::dsl::Avatar;
  using ui::dsl::Border;
  using ui::dsl::Label;

  // 账号资料卡：登录前展示引导信息
  VBox()
    .align(Alignment::Center)
    .children(
      Border()
        .background(kCard)
        .radius(24)
        .padding(24, 22)
        .width(420)
        .hcenter()
        .bind(account_)
        .child(
          VBox()
            .align(Alignment::Top)
            .children(
              Label("个人信息").size(22).color(kTitle).align(Alignment::Left),
              Avatar(96, 4).hcenter().margin_bottom(6).fallback("音").colors(
                0xffe0e7f0, 0xffeaf0f7, kMuted
              ),
              Label("未登录").size(28).color(kTitle).align(Alignment::Center).margin(0, 8),
              Label("登录 QQ 音乐，查看账号资料").size(13).color(kMuted).align(Alignment::Center),
              ProfileValidity().margin(0, 12),
              PrimaryButton("QQ 音乐扫码登录")
                .height(42)
                .on_click<&ProfilePage::show_qr_panel>(this),
              SecondaryButton("退出登录").height(42).hidden()
            )
        )
    )
    .mount_into(*this);

  set_background(kPage);

  // 扫码面板与账号资料卡互斥显示，二者挂载在页面根布局下。
  qr_ = new ProfileQr(this);
  qr_->set_visible(false);
  events().store(qr_->back_button().clicked.connect([this] {
    show_account_panel();
  }));
}

void pages::ProfilePage::show_qr_panel() const {
  account_->set_visible(false);
  qr_->set_visible(true);
}

void pages::ProfilePage::show_account_panel() const {
  qr_->set_visible(false);
  account_->set_visible(true);
}
