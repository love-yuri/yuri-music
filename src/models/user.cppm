//
// Created by love-yuri on 2026/12/2.
//

export module models:user;

import std;

/** SQLite 用户表中的账号资料。 */
export struct User {
  static constexpr std::string_view kTableName = "user"; // SQLite 表名

  std::optional<std::string> qq; // QQ 号，现有 SQLite 表允许此主键为 NULL
  std::string cookie;            // 登录 Cookie
  std::string nick_name;         // QQ 音乐昵称
  std::string avatar_url;        // 头像链接
  std::int64_t expires_at {};    // 有效期的 Unix 时间戳（秒），0 表示没有到期时间
};
