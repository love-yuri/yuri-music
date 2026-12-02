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
import yuri.ui.runtime;

using namespace sqlite;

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
  Signal<> status_changed; // 状态改变事件

  /**
   * 重新加载信息
   */
  void reload() noexcept;

  /**
   * @return 展示名称
   */
  std::string_view displayName() const noexcept {
    return display_name_;
  }

  /**
   * @return 是否拥有可用登录状态
   */
  bool loggedIn() const noexcept {
    return logged_in_;
  }

  /**
   * @return 状态信息
   */
  std::string_view status() const noexcept {
    return status_text_;
  }

  /**
   * @return 头像url
   */
  std::string_view avatarUrl() const noexcept {
    return avatar_url_;
  }

private:
  bool logged_in_ = false;                             // 是否拥有可用登录态
  std::mutex reload_mutex_;                            // 串行化登录态恢复与验证
  std::string display_name_ = "未登录";                // 展示名称
  std::string status_text_ = "登录后显示 QQ 音乐昵称"; // 登录或错误状态
  std::string avatar_url_;                             // 头像链接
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
    try {
      const auto user = yuri_music_db->query_one<User>(
        "SELECT qq, cookie, nick_name, avatar_url, expires_at "
        "FROM user WHERE cookie <> '' ORDER BY rowid DESC LIMIT 1"
      );

      if (!user) {
        yuri::warn("当前没有用户信息...");
        return;
      }

      const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
      qqmusic_session->set_cookie(user->cookie);

      if (qqmusic_session->has_login()) {
        const auto user_info = qqmusic_api::user::get_user_info();
        if (user_info.code == 0 && user_info.subcode == 0) {
          display_name_ = display_name_from(user_info);
          avatar_url_ = user_info.data.creator.headpic;
          yuri_music_db->execute(
            "UPDATE user SET nick_name = ?, avatar_url = ? WHERE qq = ? AND cookie = ?",
            {
              display_name_,
              avatar_url_,
              qqmusic_session->qq(),
              qqmusic_session->cookie(),
            }
          );
          logged_in_ = true;
          status_text_.clear();
        } else {
          logged_in_ = false;
          status_text_ = "登录状态已失效，请重新登录";
        }
      } else {
        logged_in_ = false;
        status_text_ = "登录状态已失效，请重新登录";
      }
    } catch (const std::exception &e) {
      status_text_ = "登录状态验证失败，请稍后重试";
      logged_in_ = false;
      yuri::warn("验证 QQ 音乐登录状态失败: {}", e.what());
    }

    status_changed.emit();
  });
}

/**
 * 单例
 */
UserProfileStore *instance() {
  static UserProfileStore instance;
  instance.reload();
  return &instance;
}

export UserProfileStore *user_profile_store = instance(); // 用户资料存储

} // namespace store
