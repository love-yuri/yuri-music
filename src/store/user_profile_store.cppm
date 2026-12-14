//
// Created by Codex on 2026/6/24.
//
export module store:user_profile_store;

import std;
import models;
import qq_music_api;
import sqlite;
import yuri.core;
import yuri.graphics;
import yuri.log;
import yuri.ui.core;
import yuri.ui.components;
import yuri.ui.runtime;

using namespace yuri;

using namespace sqlite;
using ui::Property;
using namespace ui::components;

/**
 * 取得 QQ 音乐昵称。
 * @param user_info QQ 音乐用户资料
 * @return 昵称，缺失时使用默认名称
 */
std::string display_name_from(const qqmusic_api::user::UserInfoResult &user_info) {
  if (!user_info.data.creator.nick.empty()) {
    return user_info.data.creator.nick;
  }
  return "QQ 音乐用户";
}

namespace store {

class UserProfileStore {
public:
  Signal<User> user_changed; // 用户信息改变事件

  /** 当前登录状态 */
  Property<LoginStatus> status;

  /** 登录或错误状态文案 */
  Property<std::string> status_text { "登录后显示 QQ 音乐昵称" };

  /** 是否拥有可用登录状态*/
  Property<bool> logged_in;

  /** 展示名称 */
  Property<std::string> nick_name { "未登录" };

  /** 头像URL */
  Property<std::string> avatar_url;

  /** 个人资料页和侧栏共用的头像 */
  Property<graphics::ImagePtr> avatar_image;

  /**
   * 重新加载信息
   */
  void reload() noexcept;

  /**
   * 重新设置cookie, 并reload
   * @param cookie 新的cookie
   * @return 是否更新成功
   */
  bool reset_cookie(std::string_view cookie);

  /**
   * 退出登录：清除已保存的 Cookie 和内存中的登录态，回到未登录
   */
  void logout() noexcept;

private:
  /**
   * 登录成功 更新用户信息
   * @param user 新的用户信息
   */
  void login_success(const User &user);

  /**
   * 清除当前账号并通知界面。
   * @param new_status 登录状态
   * @param message 状态提示
   */
  void clear_session(LoginStatus new_status, std::string_view message);

  /**
   * 在 UI 线程发布已登录的资料。界面通过属性订阅这些状态，控件只能在 UI 线程访问，
   * 而登录态的验证在后台线程完成。
   * @param user 已登录的账号
   */
  void publish_login(const User &user);

  /**
   * 在 UI 线程发布未登录状态。
   * @param new_status 登录状态
   * @param message 状态提示
   */
  void publish_logout(LoginStatus new_status, std::string_view message);

  /**
   * 在后台下载并解码头像，回到 UI 线程后发布。
   * @param url 头像地址，结果到达时账号已换成别的头像则丢弃
   */
  void load_avatar(std::string url);

  std::mutex reload_mutex_; // 串行化登录态恢复与验证
  User user_;               // 当前账号，只在持有 reload_mutex_ 时访问
};

void UserProfileStore::reload() noexcept {
  thread_manager->addTask([this] {
    const std::lock_guard lock(reload_mutex_);
    try {
      auto user = yuri_music_db->query_one<User>(
        "SELECT qq, cookie, nick_name, avatar_url, expires_at "
        "FROM user WHERE cookie <> '' ORDER BY rowid DESC LIMIT 1"
      );

      if (!user) {
        yuri::warn("当前没有用户信息...");
        clear_session(LoginStatus::LoggedOut, "登录后显示 QQ 音乐昵称");
        return;
      }

      qqmusic_session->set_cookie(user->cookie);
      if (qqmusic_session->has_login()) {
        const auto profile = qqmusic_api::user::get_user_info();
        if (profile.code == 0 && profile.subcode == 0) {
          user->nick_name = display_name_from(profile);
          user->avatar_url = profile.data.creator.headpic;
          yuri_music_db->execute(
            "UPDATE user SET nick_name = ?, avatar_url = ? WHERE qq = ?;",
            { user->nick_name, user->avatar_url, user->qq }
          );
          login_success(*user);
          return;
        }
      }
      clear_session(LoginStatus::Expired, "登录状态已失效，请重新扫码");
      // 失效只发生在恢复登录态时，提示用户需要重新扫码
      NotificationService::service().notify(
        "QQ 音乐登录状态已失效，请重新登录", NotificationType::Warning
      );
    } catch (const std::exception &e) {
      clear_session(LoginStatus::LoggedOut, "登录状态验证失败，请稍后重试");
      yuri::warn("验证 QQ 音乐登录状态失败: {}", e.what());
    }
  });
}

bool UserProfileStore::reset_cookie(const std::string_view cookie) {
  const std::lock_guard lock(reload_mutex_);
  try {
    qqmusic_session->set_cookie(cookie);
    if (!qqmusic_session->has_login()) {
      return false;
    }

    const auto remaining = qqmusic_session->expires_in();
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const std::int64_t expires_at = remaining == 0 ? 0 : now.time_since_epoch().count() + remaining;

    // 重新登录已有账号时也更新行号，使它成为下次恢复的账号。
    yuri_music_db->execute(
      "INSERT INTO user (qq, cookie, expires_at) VALUES (?, ?, ?) "
      "ON CONFLICT (qq) DO UPDATE SET "
      "cookie = excluded.cookie, expires_at = excluded.expires_at, rowid = excluded.rowid",
      { qqmusic_session->qq(), cookie, expires_at }
    );

    // 重新加载
    reload();

    return true;
  } catch (const std::exception &e) {
    yuri::warn("保存 QQ 音乐 Cookie 失败: {}", e.what());
    return false;
  }
}

void UserProfileStore::logout() noexcept {
  yuri::info("logout user profile store");
  thread_manager->addTask([this] {
    const std::lock_guard lock(reload_mutex_);
    try {
      yuri_music_db->execute("UPDATE user SET cookie = '' WHERE qq = ?", { user_.qq });
    } catch (const std::exception &e) {
      ui::dispatcher.post([this] {
        status_text = "退出登录失败，请重试";
      });
      yuri::warn("清除 QQ 音乐 Cookie 失败: {}", e.what());
      return;
    }

    clear_session(LoginStatus::LoggedOut, "登录后显示 QQ 音乐昵称");
  });
}

void UserProfileStore::login_success(const User &user) {
  // 调用方持有 reload_mutex_，这里只记下账号；界面状态回到 UI 线程再发布
  user_ = user;
  ui::dispatcher.post([this, user] {
    publish_login(user);
  });
  if (!user.avatar_url.empty()) {
    load_avatar(user.avatar_url);
  }
}

void UserProfileStore::publish_login(const User &user) {
  nick_name = user.nick_name;
  if (avatar_url.get() != user.avatar_url) {
    avatar_image.set({});
  }
  avatar_url = user.avatar_url;
  status = LoginStatus::LoggedIn;
  status_text = "已登录";
  logged_in = true;
  user_changed.emit(user);
}

void UserProfileStore::clear_session(const LoginStatus new_status, const std::string_view message) {
  qqmusic_session->set_cookie("");
  user_ = {};
  // 界面状态回到 UI 线程再发布
  ui::dispatcher.post([this, new_status, message = std::string(message)] {
    publish_logout(new_status, message);
  });
}

void UserProfileStore::publish_logout(
  const LoginStatus new_status,
  const std::string_view message
) {
  nick_name = "未登录";
  avatar_url.set({});
  avatar_image.set({});
  status = new_status;
  status_text = std::string(message);
  logged_in = false;
}

void UserProfileStore::load_avatar(const std::string url) {
  thread_manager->addTask([this, url] {
    const auto data = curl::get(url);
    if (!data) return;
    auto image = graphics::Image::from_encoded(*data);
    // 账号已经换成了别的头像时，迟到的头像直接丢弃
    ui::dispatcher.post([this, url, image = std::move(image)]() mutable {
      if (avatar_url.get() == url) {
        avatar_image = std::move(image);
      }
    });
  });
}

/**
 * 单例
 */
UserProfileStore *instance() {
  static UserProfileStore instance;
  return &instance;
}

export UserProfileStore *user_profile_store = instance(); // 用户资料存储

} // namespace store
