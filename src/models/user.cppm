//
// Created by love-yuri on 2026/12/2.
//

export module models:user;

import std;

/** SQLite 用户表中的账号资料。 */
export struct User {
  static constexpr std::string_view kTableName = "user"; // SQLite 表名

  std::string qq;               // QQ
  std::string cookie;           // 登录 Cookie
  std::string nick_name;        // QQ 音乐昵称
  std::string avatar_url;       // 头像链接
  std::int64_t expires_at {};   // 有效期的 Unix 时间戳（秒），0 表示没有到期时间
  std::int64_t refreshed_at {}; // 上次成功续期的 Unix 时间戳（秒），0 表示尚未续期
};

/**
 * 登录状态
 */
export enum class LoginStatus : std::uint8_t {
  LoggedOut, // 未登录：没有用户或已手动退出登录
  Expired,   // 已过期：有用户但无法获取信息
  LoggedIn,  // 已登录：有用户且 Cookie 有效
};
