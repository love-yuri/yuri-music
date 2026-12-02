export module pages:profile;

import yuri.ui;
import :profile_style;
import :profile_validity;
import :profile_qr;

using namespace ui::layout;
using namespace ui::widgets;
using namespace pages::profile_style;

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

  Widget *account_; // 账号资料卡内容
  ProfileQr *qr_;   // 扫码面板内容
};

} // namespace pages

pages::ProfilePage::ProfilePage(Widget *parent) : Border(parent) {
  // 整体界面居中
  set_layout(new VBoxLayout(VerticalAlignment::Center));
  set_background(kPage);

  // 背景卡片
  auto *const card = new Border(this);
  card->set_background(kCard);
  card->set_radius(24.0f);
  card->set_padding(Insets(24.0f, 22.0f));
  card->set_preferred_width(420.0f);
  card->set_horizontal_alignment(HorizontalAlignment::Center);

  // 卡片内容 垂直布局
  auto *const content = new Widget(card);
  content->set_layout(new VBoxLayout(VerticalAlignment::Top));

  // 个人信息
  make_label(content, "个人信息", 22.0f, kTitle, Alignment::CenterLeft);

  // 头像
  auto *const avatar = new Avatar(96.0f, 4.0f, content);
  avatar->set_horizontal_alignment(HorizontalAlignment::Center);
  avatar->set_margin(Insets::from_bottom(6.0f));
  avatar->set_fallback("音");
  avatar->set_colors(0xffe0e7f0, 0xffeaf0f7, kMuted);

  // 提示label
  const auto label = make_label(content, "未登录", 28.0f, kTitle, Alignment::Center);
  label->set_margin({ 0, 8 });
  make_label(content, "登录 QQ 音乐，查看账号资料", 13.0f, kMuted, Alignment::Center);

  // 剩余信息卡片
  const auto profile_validity = new ProfileValidity(content);
  profile_validity->set_margin({ 0, 12 });

  // 登录和退出登录按钮
  auto *const login = new Button("QQ 音乐扫码登录", content);
  login->set_style(button_styles(true));
  login->set_fixed_height(42.0f);
  login->set_min_width(0.0f);
  login->clicked.connect<&ProfilePage::show_qr_panel>(this);

  // 预留退出按钮的样式，由业务接入后控制显示。
  auto *const logout = new Button("退出登录", content);
  logout->set_style(button_styles(false));
  logout->set_fixed_height(42.0f);
  logout->set_min_width(0.0f);
  logout->set_visible(false);

  qr_ = new ProfileQr(content);
  qr_->set_visible(false);
  qr_->back_button().clicked.connect<&ProfilePage::show_account_panel>(this);
}

void pages::ProfilePage::show_qr_panel() const {
  account_->set_visible(false);
  qr_->set_visible(true);
}

void pages::ProfilePage::show_account_panel() const {
  qr_->set_visible(false);
  account_->set_visible(true);
}
