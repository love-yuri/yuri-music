#pragma once

/** 使用独立的账号存储和合成凭据验证每日自动续期。 */
void check_token_refresh() {
  using qqmusic_api::auth::RefreshResult;
  using qqmusic_api::user::UserInfoResult;
  auto &db = *sqlite::instance();
  db.execute("SAVEPOINT token_refresh");
  int requests = 0;
  bool fail = false;
  bool mismatch = false;
  FavoriteFixture delay;
  store::ProfileApi api { .refresh = [&]() -> qqmusic_api::Async<RefreshResult> {
                           ++requests;
                           const auto qq = mismatch ? "999" : qqmusic_session->qq();
                           co_await FavoriteFixture::Pause { delay };
                           if (fail) throw std::runtime_error("offline");
                           co_return RefreshResult { .success = true,
                                                     .cookie = "uin=" + qq + "; qm_keyst=renewed",
                                                     .expires_in = 3600 };
                         },
                          .profile = []() -> qqmusic_api::Async<UserInfoResult> {
                            UserInfoResult result {};
                            result.data.creator.nick = "测试账号";
                            co_return result;
                          } };
  const auto sync = [](store::UserProfileStore &profile) {
    profile.status_text = "pending";
    profile.reload();
    return wait_for([&] {
             return profile.status_text.get() != "pending";
           })
           && profile.logged_in.get();
  };
  const auto refreshed = [&] {
    return db.query_integer("SELECT refreshed_at FROM user WHERE qq='101'").value_or(0);
  };
  db.execute(
    "INSERT INTO user (qq,cookie,expires_at) VALUES ('101','uin=101; qm_keyst=original',0)"
  );
  {
    store::UserProfileStore first(api);
    first.reload();
    check(
      sync(first) && requests == 1 && refreshed() > 0
        && qqmusic_session->get_cookie_value("qm_keyst") == "renewed"
        && db.query_integer("SELECT expires_at-refreshed_at FROM user WHERE qq='101'") == 3600,
      "startup coalesces concurrent syncs and persists renewed credentials and expiry"
    );
  }
  store::UserProfileStore profile(api);
  qqmusic_session->set_cookie("");
  check(
    sync(profile) && requests == 1 && qqmusic_session->get_cookie_value("qm_keyst") == "renewed",
    "restart within 24 hours restores the new cookie without another refresh"
  );
  db.execute("UPDATE user SET refreshed_at=unixepoch()-86300 WHERE qq='101'");
  check(sync(profile) && requests == 1, "crossing midnight does not bypass the 24-hour limit");
  db.execute("UPDATE user SET refreshed_at=unixepoch()-86400 WHERE qq='101'");
  const auto previous = refreshed();
  fail = true;
  check(
    sync(profile) && requests == 2 && refreshed() == previous
      && qqmusic_session->get_cookie_value("qm_keyst") == "renewed",
    "refresh failure keeps the old credential and permits a retry"
  );
  fail = false;
  mismatch = true;
  check(
    sync(profile) && requests == 3 && refreshed() == previous && qqmusic_session->qq() == "101",
    "a refresh response for another account is rejected"
  );
  mismatch = false;
  check(sync(profile) && requests == 4 && refreshed() > previous, "retry succeeds after 24 hours");
  check(
    profile.reset_cookie("uin=202; qm_keyst=scan") && wait_for([&] {
      return profile.account == "202";
    }) && requests == 5,
    "a newly scanned account has an independent refresh interval"
  );
  check(
    profile.reset_cookie("uin=101; qm_keyst=rescan") && wait_for([&] {
      return profile.account == "101";
    }) && requests == 5,
    "scanning the original account again preserves its successful refresh time"
  );
  db.execute("UPDATE user SET refreshed_at=0 WHERE qq='101'");
  delay.hold = true;
  profile.reload();
  check(
    wait_for([&] {
      return static_cast<bool>(delay.gate);
    }),
    "hold refresh before logout"
  );
  profile.logout();
  check(
    wait_for([&] {
      return !profile.logged_in.get();
    }),
    "logout completes during refresh"
  );
  delay.release();
  profile.status_text = "pending";
  profile.reload();
  check(
    wait_for([&] {
      return profile.status_text.get() != "pending";
    }) && profile.status.get() == LoginStatus::LoggedOut
      && !qqmusic_session->has_login() && refreshed() == 0
      && db.query_text("SELECT cookie FROM user WHERE qq='101'") == "",
    "late refresh cannot sign an account back in"
  );
  db.execute("ROLLBACK TO token_refresh");
  db.execute("RELEASE token_refresh");
}
