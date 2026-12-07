//
// Created by yuri on 2026/2/7.
//
export module pages:settings;

import std;
import yuri.ui;
import yuri.ui.dsl;
import models;
import qq_music_api;
import store;
import :profile_qr;
import :profile_validity;

using namespace ui::layout;
using namespace ui::widgets;
using namespace ui::theme;
using namespace ui;

export namespace pages {

/** 管理 QQ 音乐登录的设置页。 */
class SettingsPage final : public Border {
public:
  /**
   * 创建设置页面。
   * @param parent 页面容器
   */
  explicit SettingsPage(Widget *parent = nullptr);

private:
  /** 打开扫码面板并获取新的二维码。 */
  void show_qr_panel() const;

  /** 退出登录 */
  void log_out() const;

  /** 返回账号设置。 */
  void show_account_panel() const;

  Widget *account_;           // 账号设置内容
  ProfileQr *qr_;             // 扫码面板
  ProfileValidity *validity_; // 登录有效期
  Button *login_button_;      // 扫码登录按钮
  Button *logout_button_;     // 退出登录按钮
};

} // namespace pages

/**
 * 格式化 QQ 音乐登录凭证的剩余时间。
 * @param remaining 剩余有效秒数
 * @return 有效期文案
 */
std::string format_remaining_time(const std::int64_t remaining) {
  if (remaining < 0) {
    return "已过期";
  }
  if (remaining == 0) {
    return "剩余时间未知";
  }

  constexpr auto kSecondsPerMinute = 60;
  constexpr auto kSecondsPerHour = 60 * kSecondsPerMinute;
  constexpr auto kSecondsPerDay = 24 * kSecondsPerHour;
  return std::format(
    "剩余 {} 天 {} 小时 {} 分钟 {} 秒",
    remaining / kSecondsPerDay,
    remaining % kSecondsPerDay / kSecondsPerHour,
    remaining % kSecondsPerHour / kSecondsPerMinute,
    remaining % kSecondsPerMinute
  );
}

pages::SettingsPage::SettingsPage(Widget *parent) : Border(parent) {
  auto &profile = *store::user_profile_store;
  set_background(kPage);
  set_padding(Insets(28.0f, 24.0f));
  auto *const content = new Widget(this);

  dsl::VBox(Alignment::Center)
    .children(
      dsl::Border().background(kCard).radius(24).padding(24, 22).width(420).hcenter().children(
        dsl::VBox(Alignment::Top)
          .children(
            Profile_qr().ref(qr_).hidden(),
            dsl::VBox(Alignment::Top)
              .ref(account_)
              .children(
                dsl::Label("QQ 音乐账号")
                  .size(22)
                  .color(kTitle)
                  .content_align(Alignment::CenterLeft),
                dsl::Avatar(96, 4)
                  .hcenter()
                  .margin_bottom(6)
                  .fallback("音")
                  .colors(kAvatarRing, kAvatarSurface, kMuted)
                  .image(profile.avatar_image),
                dsl::Label("未登录")
                  .size(28)
                  .color(kTitle)
                  .content_align(Alignment::Center)
                  .text(profile.nick_name)
                  .margin(0, 8),
                dsl::Label("")
                  .text(profile.status_text)
                  .size(13)
                  .color(kMuted)
                  .content_align(Alignment::Center),
                profile_validity().ref(validity_).margin(6, 8),
                dsl::PrimaryButton("QQ 音乐扫码登录")
                  .ref(login_button_)
                  .height(42)
                  .on_click<&SettingsPage::show_qr_panel>(this),
                dsl::SecondaryButton("刷新有效期")
                  .ref(logout_button_)
                  .height(42)
                  .on_click<&SettingsPage::log_out>(this)
              )
          )
      )
    )
    .mount(content);

  connect<&SettingsPage::show_account_panel>(qr_->back_button().clicked);
  events().store(profile.logged_in.bind([this](const bool logged_in) {
    login_button_->set_visible(!logged_in);
    logout_button_->set_visible(logged_in);
    validity_->set_remaining_text(
      logged_in ? format_remaining_time(qqmusic_session->expires_in()) : "登录后查看"
    );
    if (logged_in) {
      show_account_panel();
    }
  }));
  connect(profile.user_changed, [this](const User &) {
    validity_->set_remaining_text(format_remaining_time(qqmusic_session->expires_in()));
  });
}

void pages::SettingsPage::show_qr_panel() const {
  account_->set_visible(false);
  qr_->set_visible(true);
  qr_->start_login();
}

void pages::SettingsPage::log_out() const {
  thread_manager->addTask([] {
    const auto res = qqmusic_api::auth::refresh();
    store::user_profile_store->reset_cookie(res.cookie);
  });
}

void pages::SettingsPage::show_account_panel() const {
  qr_->set_visible(false);
  account_->set_visible(true);
}
