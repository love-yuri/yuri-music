#pragma once

// 仅在离线模式注册。事件从 Vue 控件走到真实状态层，只替代网络请求。
struct FavoriteFixture {
  using Index = qqmusic_api::playlist::FavoriteIndex;
  using Change = qqmusic_api::playlist::FavoriteChange;
  bool hold = false, fail = false;
  int writes = 0, reads = 0, dislikes = 0;
  std::uint64_t rejected_id = 0;
  std::coroutine_handle<> gate;
  Change last;
  std::string account, key;

  struct Pause {
    FavoriteFixture &fixture;

    bool await_ready() const noexcept {
      return !fixture.hold;
    }

    void await_suspend(std::coroutine_handle<> h) {
      fixture.gate = h;
    }

    void await_resume() noexcept {
    }
  };

  void release() {
    hold = false;
    if (auto h = std::exchange(gate, {})) h.resume();
  }

  qqmusic_api::Async<Index> read() {
    ++reads;
    co_await Pause { *this };
    co_return Index {
      .code = 0, .tid = 6789, .dir_id = 201, .songs = { { "qa-b", 202 }, { "qa-d", 204 } }
    };
  }

  qqmusic_api::Async<std::uint64_t> write(std::string owner, std::string mid, Change value) {
    ++writes;
    last = value;
    account = std::move(owner);
    key = std::move(mid);
    co_await Pause { *this };
    co_return fail ? 0 : value.song_id;
  }

  qqmusic_api::Async<bool> feedback(std::string owner, std::string mid, std::uint64_t id) {
    ++dislikes;
    account = std::move(owner);
    key = std::move(mid);
    rejected_id = id;
    co_await Pause { *this };
    co_return !fail;
  }

  music::FeedbackApi feedback_api() {
    return [this](std::string owner, std::string mid, std::uint64_t id) {
      return feedback(std::move(owner), std::move(mid), id);
    };
  }

  music::FavoriteApi api() {
    return { .read =
               [this] {
                 return read();
               },
             .write =
               [this](std::string user, std::string mid, Change request) {
                 return write(std::move(user), std::move(mid), request);
               } };
  }
};

FavoriteFixture fixture;

void check_favorites(MainWindow &window) {
  auto &state = music::library();
  auto &list = state.favorites;
  auto finished = [&](const std::string &mid) {
    return wait_for(
      [&] {
        return !list.pending(mid);
      },
      2
    );
  };
  // 上一条用例中的插播提示按真实时钟消失，不让它遮挡刷新图标。
  for (auto *overlay : window.overlays())
    if (dynamic_cast<ui::components::NotificationContainer *>(overlay)) overlay->set_visible(false);
  auto &profile = *store::user_profile_store;
  auto &queue = player::playlist_player();
  state.visit("home");
  profile.account = "offline-example";
  profile.nick_name = "旅人";
  profile.logged_in = true;
  check(
    wait_for([&] {
      return list.ready();
    }) && list.liked("qa-b")
      && !list.liked("qa-a"),
    "preload favorite index"
  );
  // 先打开本地路由挂载列表，避免发起线上歌单请求。
  state.visit("recent");
  wait_for([&] {
    return !state.busy.get();
  });
  state.route = "daily";
  state.title = "每日推荐";
  state.subtitle = state.calendar.get();
  std::vector<SongInfo> songs {
    { .title = "经过海岸线",
      .artist = "南风",
      .album_name = "凌晨四点",
      .duration = 195,
      .mid = "qa-a",
      .id = 201 },
    { .title = "飞越山间",
      .artist = "沿岸乐队",
      .album_name = "雾中来信",
      .duration = 227,
      .mid = "qa-b",
      .id = 202 },
    { .title = "周末的雨",
      .artist = "青川",
      .album_name = "晚春",
      .duration = 256,
      .mid = "qa-c",
      .id = 203 },
    { .title = "在日出之前",
      .artist = "南风",
      .album_name = "凌晨四点",
      .duration = 197,
      .mid = "qa-d",
      .id = 204 },
    { .title = "星星入海",
      .artist = "沿岸乐队",
      .album_name = "雾中来信",
      .duration = 212,
      .mid = "qa-e",
      .id = 205 }
  };
  auto source = std::make_shared<player::PlaylistSource>(songs, player::Feed::Daily);
  state.set_list(source);
  state.song = songs[0].title;
  state.artist = songs[0].artist;
  state.has_song = true;
  state.playing_mid = songs[0].mid;
  state.dark = true;
  settle(window);
  window.on_pointer_motion(1027, 86);
  snap(window, "refresh-hover");
  state.dark = false;
  snap(window, "refresh-light");
  right_click(window, 1017, 179);
  auto *menu = visible_menu(window);
  check(
    menu && menu->x() + menu->width() <= 1018 && !fixture.writes,
    "right click on heart clamps menu without toggling favorite"
  );
  if (menu) {
    window.on_pointer_motion(menu->x() + 50, menu->y() + 24);
    snap(window, "context-menu-light");
    escape(window);
  }
  state.dark = true;
  state.busy = true;
  settle(window);
  click(window, 1027, 86);
  check(
    state.busy.get() && state.tracks.get().size() == songs.size(),
    "busy refresh does not replace list"
  );
  state.busy = false;
  fixture.hold = true;
  click(window, 1006, 179);
  check(
    fixture.writes == 1 && fixture.last.liked && fixture.last.song_id == 201
      && fixture.last.dir_id == 201 && fixture.last.tid == 6789
      && fixture.account == "offline-example" && fixture.key == "qa-a",
    "heart sends exact owner, song and playlist"
  );
  check(
    list.liked("qa-a") && list.pending("qa-a") && !player::bass24_player().current_song()
      && !queue.source(),
    "row heart updates immediately without playback"
  );
  click(window, 295, 696);
  click(window, 1006, 179);
  check(
    fixture.writes == 1 && !state.detail.get(),
    "pending hearts share one write and suppress parent clicks"
  );
  fixture.release();
  check(
    wait_for([&] {
      return !list.pending("qa-a");
    }) && list.liked("qa-a"),
    "add favorite committed"
  );
  window.on_pointer_leave();
  snap(window, "hearts");
  click(window, 295, 696);
  check(
    finished("qa-a") && fixture.writes == 2 && !fixture.last.liked && !list.liked("qa-a")
      && !state.detail.get(),
    "player bar can unlike the same song"
  );
  window.on_resize(464, 470);
  settle(window);
  right_click(window, 409, 175);
  menu = visible_menu(window);
  check(
    menu && menu->x() >= 0 && menu->x() + menu->width() <= window.content_width()
      && fixture.writes == 2,
    "compact row menu stays inside the window"
  );
  escape(window);
  click(window, 409, 175);
  check(finished("qa-a") && fixture.writes == 3 && list.liked("qa-a"), "compact row adds favorite");
  click(window, 87, 425);
  check(
    finished("qa-a") && fixture.writes == 4 && !list.liked("qa-a"),
    "compact player removes favorite"
  );
  window.on_resize(1080, 740);
  state.route = "radio";
  state.panel = "radio";
  state.set_list(std::make_shared<player::PlaylistSource>(songs, player::Feed::Radio));
  settle(window);
  click(window, 758, 583);
  check(
    finished("qa-a") && fixture.writes == 5 && list.liked("qa-a")
      && !player::bass24_player().current_song(),
    "radio heart adds displayed song"
  );
  state.route = "favorites";
  state.panel = "list";
  state.title = "我喜欢";
  state.subtitle = "QQ 音乐收藏的歌曲";
  auto original = std::make_shared<player::PlaylistSource>(
    std::vector<SongInfo> { songs[0], songs[1], songs[3] }, player::Feed::Favorites
  );
  state.set_list(original);
  queue.set_source(original);
  settle(window);
  click(window, 1006, 179);
  check(
    finished("qa-a") && fixture.writes == 6 && state.tracks.get().size() == 2
      && state.tracks.get().front().mid == "qa-b" && !list.liked("qa-a"),
    "confirmed unlike removes only that row"
  );
  check(
    queue.source() == original && queue.source()->size() == 3,
    "unlike preserves active playback source"
  );
  fixture.fail = true;
  click(window, 1006, 179);
  check(
    finished("qa-b") && fixture.writes == 7 && fixture.key == "qa-b" && list.liked("qa-b")
      && !list.pending("qa-b") && state.tracks.get().size() == 2,
    "rejected unlike rolls back without losing row"
  );
  fixture.fail = false;
  fixture.hold = true;
  click(window, 1006, 179);
  check(
    fixture.writes == 8 && list.pending("qa-b") && !list.liked("qa-b")
      && state.tracks.get().size() == 2,
    "row remains until confirmed"
  );
  state.visit("home");
  profile.account.clear();
  profile.nick_name = "未登录";
  profile.logged_in = false;
  fixture.release();
  settle(window);
  check(
    !list.ready() && !list.liked("qa-b") && !list.liked("qa-d") && !list.pending("qa-b"),
    "logout discards late response"
  );
  fixture.hold = true;
  list.reset("offline-example");
  list.toggle("qa-b", 0);
  list.toggle("qa-b", 0);
  check(fixture.writes == 8 && list.pending("qa-b"), "defer duplicate intent while reading index");
  fixture.release();
  check(
    wait_for([&] {
      return !list.pending("qa-b");
    }) && fixture.writes == 9
      && !fixture.last.liked && fixture.last.song_id == 202 && !list.liked("qa-b"),
    "deferred unlike uses index id"
  );
  list.reset({});
  state.playing_mid.set({});
  state.has_song = false;
  for (auto *overlay : window.overlays())
    if (dynamic_cast<ui::components::NotificationContainer *>(overlay)) overlay->set_visible(true);
}
