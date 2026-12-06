//
// Created by Codex on 2026/6/24.
//
export module store:user_profile_store;

import std;
import models;
import qq_music_api;
import sqlite;
import yuri.core;
import yuri.log;
import yuri.ui.widgets;
import models;

using namespace sqlite;
using namespace ui::widgets;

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
  Property<std::string> nick_name;

  /** 头像URL */
  Property<std::string> avatar_url;

  /**
   * 重新加载信息
   */
  void reload() noexcept;

  /**
   * 退出登录：清除已保存的 Cookie 和内存中的登录态，回到未登录
   */
  void logout() noexcept;

private:
  std::mutex reload_mutex_; // 串行化登录态恢复与验证
  User user_;

  /**
   * 登录成功 更新用户信息
   * @param user 新的用户信息
   */
  void login_success(const User &user);
};

/**
 * 保存登录 Cookie，以便启动时恢复最近登录的账号。
 * @param cookie 完整 Cookie 头内容
 * @return 是否保存成功
 */
export bool save_login_cookie(const std::string_view cookie) {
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
    return true;
  } catch (const std::exception &e) {
    yuri::warn("保存 QQ 音乐 Cookie 失败: {}", e.what());
    return false;
  }
}

void UserProfileStore::reload() noexcept {
  yuri::info("reload user profile store");
  thread_manager->addTask([this] {
    const std::lock_guard lock(reload_mutex_);
    status_text = "登录后显示 QQ 音乐昵称";
    status = LoginStatus::LoggedOut;
    try {
      auto user = yuri_music_db->query_one<User>(
        "SELECT qq, cookie, nick_name, avatar_url, expires_at "
        "FROM user WHERE cookie <> '' ORDER BY rowid DESC LIMIT 1"
      );

      if (!user) {
        yuri::warn("当前没有用户信息...");
      } else {
        qqmusic_session->set_cookie(user->cookie);

        if (qqmusic_session->has_login()) {
          const auto profile = qqmusic_api::user::get_user_info();
          if (profile.code == 0 && profile.subcode == 0) {
            user->nick_name = display_name_from(profile);
            user->avatar_url = profile.data.creator.headpic;
            yuri_music_db->execute(
              "UPDATE user SET nick_name = ?, avatar_url = ? WHERE qq = ?;",
              {
                user->nick_name,
                user->avatar_url,
                user->qq,
              }
            );
            login_success(user.value());
          }
        }
      }
    } catch (const std::exception &e) {
      status_text = "登录状态验证失败，请稍后重试";
      yuri::warn("验证 QQ 音乐登录状态失败: {}", e.what());
    }
  });
}

void UserProfileStore::logout() noexcept {
  yuri::info("logout user profile store");
  thread_manager->addTask([this] {
    const std::lock_guard lock(reload_mutex_);
    try {
      yuri_music_db->execute("UPDATE user SET cookie = '' WHERE qq = ?", { user_.qq });
    } catch (const std::exception &e) {
      yuri::warn("清除 QQ 音乐 Cookie 失败: {}", e.what());
    }

    qqmusic_session->set_cookie("");
    status_text = "登录后显示 QQ 音乐昵称";
  });
}

void UserProfileStore::login_success(const User &user) {
  user_ = user;
  nick_name = user.nick_name;
  avatar_url = user.avatar_url;
  status = LoginStatus::LoggedIn;
  status_text = "";
  logged_in = true;
  user_changed.emit(user);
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
