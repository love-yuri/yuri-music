export module store:history;

import std;
import sqlite;

namespace store {

/** 保持数据库顺序，只在显示或播放时按 MID 解析歌曲详情。 */
export struct RecentTrack {
  std::string mid; // 歌曲标识
};

/**
 * 记录已开始播放的歌曲。重听置顶，数据库触发器在同一事务中保留最近 500 首。
 * @param owner 账号，访客为空
 * @param mid 歌曲标识
 */
export void remember(const std::string_view owner, const std::string_view mid) {
  if (mid.empty()) return;
  sqlite::instance()->execute(
    "INSERT OR REPLACE INTO recent_track (owner, mid, played_at) VALUES (?, ?, unixepoch())",
    { owner, mid }
  );
}

/**
 * 读取一个账号的播放顺序，避免翻页期间重听置顶改变后续页的下标。
 * @param owner 账号，访客为空
 * @return 从新到旧的歌曲标识
 */
export std::vector<RecentTrack> recent(const std::string_view owner) {
  return sqlite::instance()->query_all<RecentTrack>(
    "SELECT mid FROM recent_track WHERE owner = ? ORDER BY seq DESC LIMIT 500", { owner }
  );
}

} // namespace store
