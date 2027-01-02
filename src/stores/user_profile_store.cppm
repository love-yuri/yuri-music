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

/** 离线验证可以替换续期和资料请求，不向真实账号发送请求。 */
export struct ProfileApi {
  std::function<qqmusic_api::Async<qqmusic_api::auth::RefreshResult>()> refresh =
    qqmusic_api::auth::refresh; // 续期当前账号
  std::function<qqmusic_api::Async<qqmusic_api::user::UserInfoResult>()> profile =
    qqmusic_api::user::get_user_info; // 校验登录并获取资料
};

export class UserProfileStore : public ui::runtime::AsyncLifetime {
public:
  /**
   * 创建账号状态。
   * @param api 续期和资料接口
   */
  explicit UserProfileStore(ProfileApi api = {});

  std::string account;       // 已确认的账号，用于隔离最近播放
  std::string euin;          // 服务端返回的专辑查询标识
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

  /** 登录或同步账号时，尝试为超过 24 小时未续期的凭据续期，再验证资料。 */
  ui::runtime::DetachedTask reload();

  /**
   * 重新设置cookie, 并reload
   * @param cookie 新的cookie
   * @return 是否更新成功
   */
  bool reset_cookie(std::string_view cookie);

  /**
   * 退出登录：清除已保存的 Cookie 和内存中的登录态，回到未登录
   */
  ui::runtime::DetachedTask logout();

private:
  /**
   * 只接受同一账号的有效新凭证，持久化后再替换内存会话。
   * @param user 此次加载的账号
   * @param result 服务端返回的续期结果
   * @return 数据库中的会话是否仍属于当前请求
   */
  bool apply_refresh(User &user, const qqmusic_api::auth::RefreshResult &result);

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
  ui::runtime::DetachedTask load_avatar(std::string url);

  ProfileApi api_;             // 当前账号使用的网络接口
  bool syncing_ = false;       // 合并同时发生的启动和同步请求
  std::uint64_t revision_ = 0; // 仅 UI 线程读写，换号或退出后旧响应失效
  User user_;                  // 当前账号，仅 UI 线程读写
};

using CookieSession = std::remove_pointer_t<decltype(qqmusic_session)>;
constexpr std::int64_t kRefreshInterval = 24 * 60 * 60; // 按连续 24 小时限频

/**
 * 获取用于记录续期时间的系统时间。
 * @return 当前 Unix 时间戳（秒）
 */
std::int64_t unix_seconds() {
  using namespace std::chrono;
  return floor<seconds>(system_clock::now()).time_since_epoch().count();
}

UserProfileStore::UserProfileStore(ProfileApi api) : api_(std::move(api)) {
}

bool UserProfileStore::apply_refresh(User &user, const qqmusic_api::auth::RefreshResult &result) {
  if (!result.success || result.code != 0 || result.cookie.empty()) return true;
  CookieSession candidate;
  candidate.set_cookie(result.cookie);
  if (!candidate.has_login() || candidate.qq() != user.qq) return true;

  const auto now = unix_seconds();
  const auto remaining = result.expires_in != 0 ? result.expires_in : candidate.expires_in();
  if (remaining < 0 || remaining > std::numeric_limits<std::int64_t>::max() - now) return true;
  const auto expires_at = remaining > 0 ? now + remaining : 0;
  // 同一条 UPDATE 保存凭据与成功时间。其他进程已经换号、退出或续期时重新加载。
  const auto saved = yuri_music_db->query_integer(
    "UPDATE user SET cookie=?, expires_at=?, refreshed_at=? "
    "WHERE qq=? AND cookie=? AND refreshed_at=? AND rowid=(SELECT max(rowid) FROM user) "
    "RETURNING refreshed_at",
    { result.cookie, expires_at, now, user.qq, user.cookie, user.refreshed_at }
  );
  if (!saved) return false;

  user.cookie = result.cookie;
  user.expires_at = expires_at;
  user.refreshed_at = now;
  qqmusic_session->set_cookie(user.cookie);
  // 资料请求返回前仍可退出，此时退出操作必须清除新凭据。
  if (user_.qq == user.qq) user_ = user;
  return true;
}

ui::runtime::DetachedTask UserProfileStore::reload() {
  if (syncing_) co_return;
  syncing_ = true;
  const auto revision = ++revision_;
  std::optional<User> user;
  bool valid = false;
  bool failed = false;
  std::string encrypted;
  try {
    co_await ui::runtime::background();
    // 最新一行的空凭据表示用户主动退出。不能跳过这一行后自动登录更早的账号。
    user = yuri_music_db->query_one<User>(
      "SELECT qq, cookie, nick_name, avatar_url, expires_at, refreshed_at "
      "FROM user ORDER BY rowid DESC LIMIT 1"
    );
    // 版本号、全局会话和属性只在主线程读写，退出时不能被较早的请求重新登录。
    co_await ui::runtime::ui_thread();
    if (revision != revision_) co_return;
    if (!user || user->cookie.empty()) {
      syncing_ = false;
      clear_session(LoginStatus::LoggedOut, "登录后显示 QQ 音乐昵称");
      co_return;
    }
    qqmusic_session->set_cookie(user->cookie);
    if (qqmusic_session->has_login() && qqmusic_session->qq() == user->qq) {
      if (user->refreshed_at <= unix_seconds() - kRefreshInterval) {
        qqmusic_api::auth::RefreshResult result;
        try {
          result = co_await api_.refresh();
        } catch (const std::exception &) {
          // 续期接口暂时不可用时，继续验证原凭据，下次登录仍可重试。
        }
        co_await ui::runtime::ui_thread();
        if (revision != revision_) co_return;
        if (!apply_refresh(*user, result)) {
          syncing_ = false;
          reload();
          co_return;
        }
      }
      const auto profile = co_await api_.profile();
      if (
        profile.code == 0 && profile.subcode == 0
        && (profile.data.creator.uin || !profile.data.creator.nick.empty())
      ) {
        user->nick_name = display_name_from(profile);
        user->avatar_url = profile.data.creator.headpic;
        encrypted = profile.data.creator.encrypt_uin.empty() ?
                      profile.data.creator.uin_web :
                      profile.data.creator.encrypt_uin;
        yuri_music_db->execute(
          "UPDATE user SET nick_name = ?, avatar_url = ? WHERE qq = ? AND cookie = ?;",
          { user->nick_name, user->avatar_url, user->qq, user->cookie }
        );
        valid = true;
      }
    }
  } catch (const std::exception &) {
    failed = true;
  }
  co_await ui::runtime::ui_thread();
  if (revision != revision_) co_return;
  syncing_ = false;
  if (valid) {
    account = user->qq;
    euin = std::move(encrypted);
    user_ = std::move(*user);
    publish_login(user_);
  } else if (failed) {
    clear_session(LoginStatus::LoggedOut, "登录状态验证失败，请稍后重试");
  } else {
    clear_session(LoginStatus::Expired, "登录状态已失效，请重新扫码");
    NotificationService::service().notify(
      "QQ 音乐登录状态已失效，请重新登录", NotificationType::Warning
    );
  }
}

bool UserProfileStore::reset_cookie(const std::string_view cookie) {
  try {
    CookieSession candidate;
    candidate.set_cookie(cookie);
    if (!candidate.has_login()) {
      return false;
    }

    const auto remaining = candidate.expires_in();
    const std::int64_t expires_at = remaining == 0 ? 0 : unix_seconds() + remaining;

    // 重新登录已有账号时也更新行号，使它成为下次恢复的账号。
    yuri_music_db->execute(
      "INSERT INTO user (qq, cookie, expires_at) VALUES (?, ?, ?) "
      "ON CONFLICT (qq) DO UPDATE SET "
      "cookie = excluded.cookie, expires_at = excluded.expires_at, rowid = excluded.rowid",
      { candidate.qq(), cookie, expires_at }
    );

    syncing_ = false;
    status_text = "正在同步账号…";
    reload();

    return true;
  } catch (const std::exception &e) {
    yuri::warn("保存 QQ 音乐 Cookie 失败: {}", e.what());
    return false;
  }
}

ui::runtime::DetachedTask UserProfileStore::logout() {
  const auto revision = ++revision_;
  syncing_ = true;
  const auto qq = user_.qq;
  const auto cookie = user_.cookie;
  bool failed = false;
  co_await ui::runtime::background();
  try {
    yuri_music_db->execute(
      "UPDATE user SET cookie = '' WHERE qq = ? AND cookie = ?", { qq, cookie }
    );
  } catch (const std::exception &error) {
    failed = true;
    warn("清除 QQ 音乐 Cookie 失败: {}", error.what());
  }
  co_await ui::runtime::ui_thread();
  if (revision != revision_) co_return;
  syncing_ = false;
  if (failed) {
    status_text = "退出登录失败，请重试";
    co_return;
  }
  clear_session(LoginStatus::LoggedOut, "登录后显示 QQ 音乐昵称");
}

void UserProfileStore::publish_login(const User &user) {
  nick_name = user.nick_name;
  if (avatar_url.get() != user.avatar_url) {
    avatar_image.set({});
  }
  avatar_url = user.avatar_url;
  if (!user.avatar_url.empty()) {
    load_avatar(user.avatar_url);
  }
  status = LoginStatus::LoggedIn;
  status_text = "已登录";
  logged_in = true;
  user_changed.emit(user);
}

void UserProfileStore::clear_session(const LoginStatus new_status, const std::string_view message) {
  qqmusic_session->set_cookie("");
  user_ = {};
  account.clear();
  euin.clear();
  publish_logout(new_status, message);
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

ui::runtime::DetachedTask UserProfileStore::load_avatar(const std::string url) {
  graphics::ImagePtr image;
  try {
    image = graphics::Image::from_encoded(co_await qqmusic_api::user::get_avatar(url));
  } catch (const std::exception &) {
    // 非必要的头像下载失败时保持占位，不影响登录结果。
  }
  if (!image) co_return;
  co_await ui::runtime::ui_thread();
  // 账号已经换成了别的头像时，迟到的头像直接丢弃。
  if (avatar_url.get() == url) {
    avatar_image = std::move(image);
  }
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
