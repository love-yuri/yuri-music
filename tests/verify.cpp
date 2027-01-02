/** 离线渲染和事件回归。与发行版共用窗口、绑定、数据库和原生控件。 */
import std;
import yuri.application;
import yuri.core;
import yuri.ui;
import yuri.platform;
import main_window;
import lyrics_window;
import performance_window;
import yuri.views.pages.performance;
import music.desktop;
import music.library;
import music.stage;
import music.metrics;
import music.artwork;
import player;
import store;
import models;
import sqlite;
import qq_music_api;
import yuri.graphics;
import yuri.graphics.rhi;

void memory_bytes(std::uint64_t &, std::uint64_t &, std::uint64_t &);
#include "silence.hpp"
#include "render_bench.hpp"

using namespace yuri;

namespace {

std::ofstream report;
int failures = 0;

void check(bool ok, std::string_view what) {
  if (!ok) ++failures;
  report << (ok ? "PASS " : "FAIL ") << what << std::endl;
}

void settle(ui::Window &window) {
  for (int pass = 0; pass < 3; ++pass) {
    ui::dispatcher.process_pending();
    window.content().update_layout();
    window.arrange_overlays();
    ui::seek_animations(window, 600.);
  }
}

void snap(ui::Window &window, const std::string &name) {
  settle(window);
  // 首帧绘制启动 CSS 关键帧，之后再前进到稳定画面。
  (void)ui::capture(window, ui::theme::theme().colors.page, .25f);
  settle(window);
  check(ui::save_capture(window, name + ".png", ui::theme::theme().colors.page, 1.f), name);
}

void click(ui::Window &window, float x, float y) {
  window.on_pointer_motion(x, y);
  window.on_pointer_button(ui::MouseButton::Left, true, x, y);
  window.on_pointer_button(ui::MouseButton::Left, false, x, y);
  settle(window);
}

ui::components::ContextMenu *visible_menu(ui::Window &window) {
  for (auto *overlay : window.overlays()) {
    if (auto *menu = dynamic_cast<ui::components::ContextMenu *>(overlay); menu && menu->visible())
      return menu;
  }
  return nullptr;
}

void right_click(ui::Window &window, float x, float y) {
  window.on_pointer_motion(x, y);
  window.on_pointer_button(ui::MouseButton::Right, true, x, y);
  window.on_pointer_button(ui::MouseButton::Right, false, x, y);
  settle(window);
}

void escape(ui::Window &window) {
  window.handle_event(platform::KeyPress { platform::Key::Escape });
  window.handle_event(platform::KeyRelease { platform::Key::Escape });
  settle(window);
}

template <typename Predicate>
bool wait_for(Predicate done, int seconds = 5) {
  using namespace std::chrono;
  const auto limit = steady_clock::now() + std::chrono::seconds(seconds);
  while (!done() && steady_clock::now() < limit) {
    ui::dispatcher.process_pending();
    std::this_thread::sleep_for(milliseconds(3));
  }
  return done();
}

#include "memory.hpp"
#include "favorite_fixture.hpp"
#include "token_refresh.hpp"

// 只检查扫码入口能否拿到可显示的二维码并立即取消，不落盘、不等待扫码。
void check_login_panel() {
  auto &state = music::library();
  state.visit("account");
  const bool ready = wait_for(
    [&] {
      return state.login.qr.get() || !state.login.pending.get();
    },
    12
  );
  check(ready && state.login.qr.get(), "login panel receives image");
  state.visit("home");
  check(!state.login.qr.get() && !state.login.pending.get(), "leaving account cancels polling");
}

// 按需用应用本身的登录流程验证元数据。只附加只读库，更新拦截于临时视图。
// 不播放音频，测试日志只含数量与检查结果，不保存账号信息、曲目、歌词或图片。
void check_live_metadata(std::string path) {
  attach_profile(std::move(path));
  check_login_panel();
  auto &profile = *store::user_profile_store;
  profile.reload();
  wait_for(
    [&] {
      return profile.logged_in.get() || profile.status.get() == LoginStatus::Expired;
    },
    12
  );
  check(profile.logged_in.get(), "existing profile verified");
  if (!profile.logged_in.get()) return;
  check(!profile.euin.empty(), "encrypted profile id available");
  check(profile.account == qqmusic_session->credentials().qq, "playlist owner matches session");
  auto &state = music::library();
  check(
    wait_for(
      [&] {
        return state.favorites.ready();
      },
      25
    ),
    "favorite index available"
  );
  for (const std::string id : { "daily", "mix", "radio", "favorites", "albums" }) {
    state.visit(id);
    bool done = wait_for(
      [&] {
        return !state.busy.get();
      },
      20
    );
    check(done && state.notice.get().empty(), id + " request");
    if (id == "albums") {
      report << "album rows " << state.albums.get().size() << std::endl;
      if (!state.albums.get().empty()) {
        state.open_album(state.albums.get().front().mid);
        done = wait_for(
          [&] {
            return !state.busy.get();
          },
          20
        );
        check(done && state.notice.get().empty() && !state.tracks.get().empty(), "album tracks");
      }
    } else if (id == "radio" || id == "mix") {
      check(
        state.panel.get() == "radio" && !state.radio_mid.get().empty()
          && !state.radio_title.get().empty(),
        id + " swipe data"
      );
      const auto before = state.radio_mid.get();
      state.next_page();
      check(
        wait_for(
          [&] {
            return !state.busy.get();
          },
          20
        ) && before == state.radio_mid.get()
          && state.notice.get().empty(),
        id + " pagination keeps displayed song"
      );
      continue;
    }
    report << id << " rows " << state.tracks.get().size() << std::endl;
    if (id == "daily") check(!state.tracks.get().empty(), id + " data");
    if (id == "daily" && !state.tracks.get().empty()) {
      const auto key = state.tracks.get().front().cover;
      if (!key.empty()) {
        const auto small = music::artwork_cache().get(key, false);
        const auto large = music::artwork_cache().get(key, true);
        check(music::artwork_cache().get(key, true) == large, "cover request reused");
        check(
          wait_for(
            [&] {
              return small->get() && large->get();
            },
            10
          ),
          "thumbnail and cover decoded"
        );
      }
    }
    if (id == "favorites") {
      check(
        !state.tracks.get().empty()
          && std::ranges::all_of(
            state.tracks.get(),
            [&](const auto &row) {
              return state.favorites.liked(row.mid);
            }
          ),
        "all shown favorite hearts agree with account index"
      );
    }
    if (id == "favorites") {
      auto before = state.tracks.get().size();
      state.next_page();
      done = wait_for(
        [&] {
          return !state.busy.get();
        },
        20
      );
      report << id << " after page " << state.tracks.get().size() << std::endl;
      check(
        done && state.notice.get().empty() && state.tracks.get().size() >= before,
        id + " pagination"
      );
      if (id == "favorites") {
        check(
          std::ranges::all_of(
            state.tracks.get(),
            [&](const auto &row) {
              return state.favorites.liked(row.mid);
            }
          ),
          "second page hearts agree with index"
        );
      }
    }
  }
}

void check_discovery() {
  using qqmusic_api::discovery::feedback_succeeded;
  check(
    feedback_succeeded(R"({"code":0,"req_1":{"code":0,"data":{"Retcode":0}}})")
      && !feedback_succeeded(R"({"code":1,"req_1":{"code":0,"data":{"Retcode":0}}})")
      && !feedback_succeeded(R"({"code":0,"req_1":{"code":1,"data":{"Retcode":0}}})")
      && !feedback_succeeded(R"({"code":0,"req_1":{"code":0,"data":{"Retcode":7}}})")
      && !feedback_succeeded(R"({"code":0,"req_1":{"code":0,"data":{}}})")
      && !feedback_succeeded(R"({"code":0,"req_1":{"code":0,"data":null}})"),
    "feedback requires all three success codes"
  );
  qqmusic_api::playlist::UserPlaylistsResult example {};
  example.data.disslist = { { .diss_name = "我喜欢", .dirid = 407, .tid = 642 },
                            { .diss_name = "系统列表", .dirid = 201, .tid = 522 } };
  check(
    example.favorites() && example.favorites()->tid == 522,
    "system playlist wins over a user-created namesake"
  );
  example.code = -1;
  check(!example.favorites(), "failed directory lookup refuses a write target");
  using qqmusic_api::playlist::playlist_write_succeeded;
  check(
    playlist_write_succeeded(R"({"code":0,"req_1":{"code":0,"data":{"retCode":0}}})"),
    "playlist successful write"
  );
  check(
    !playlist_write_succeeded(R"({"code":1000,"req_1":{"code":0,"data":{"retCode":0}}})")
      && !playlist_write_succeeded(R"({"code":0,"req_1":{"code":7,"data":{"retCode":0}}})")
      && !playlist_write_succeeded(R"({"code":0,"req_1":{"code":0,"data":{"retCode":12}}})")
      && !playlist_write_succeeded(R"({"code":0,"req_1":{"code":0,"data":{"retCode":null}}})")
      && !playlist_write_succeeded(R"({"code":0,"req_1":{"code":0,"data":{}}})")
      && !playlist_write_succeeded(std::string(400, ' ')),
    "gateway, request and business write errors cannot be mistaken for success"
  );
  using namespace qqmusic_api::discovery;
  const auto hidden = parse_albums(R"({"code":0,"req_1":{"code":0,"data":{"hide":true}}})", 0);
  check(hidden.code == 403, "hidden albums");
  const auto albums = parse_albums(
    R"({"code":0,"req_1":{"code":0,"data":{"total":7,"hasmore":1,"v_list":[{"mid":"A","pmid":"P","name":"Album","v_singer":[{"name":"XYZ"}],"songnum":9},{"mid":""}]}}})",
    2
  );
  check(
    albums.code == 0 && albums.next == 4 && albums.more && albums.items.size() == 1
      && albums.items[0].v_singer.at(0).name == "XYZ",
    "album offset ignores filtered records"
  );
  const auto rows = parse_album_tracks(
    R"({"code":0,"req_1":{"code":0,"data":{"totalNum":4,"songList":[{"songInfo":{"mid":"B","interval":120,"singer":[{"name":"ABC"}]}}]}}})",
    3
  );
  check(
    rows.code == 0 && rows.next == 4 && !rows.more && rows.items.size() == 1
      && SongInfo::from_api(rows.items[0]).artist == "ABC",
    "album track nested metadata"
  );
  const auto radar = parse_radar(
    R"({"code":0,"req_1":{"code":0,"data":{"HasMore":true,"VecSongs":[{"Track":{"mid":"C","title":"sample","album":{"mid":"abc"}}}]}}})",
    1
  );
  check(
    radar.code == 0 && radar.more && radar.next == 2 && radar.items.size() == 1
      && radar.items[0].album.mid == "abc",
    "radar nested track"
  );
  check(
    parse_radar(R"({"code":0,"req_1":{"code":1000,"data":null}})", 1).code == 1000
      && parse_album_tracks(R"({"code":0})", 0).code != 0
      && parse_albums(R"({"code":29,"req_1":{"code":0}})", 0).code == 29,
    "gateway, account and missing reply errors"
  );
}

std::string latest_title; // 模拟服务端修改曲名

/**
 * 为离线播放历史返回合成的音乐元数据。
 * @param mid 本地测试标识
 * @return 与标识匹配的歌曲
 */
SonglistType history_song(const std::string &mid) {
  SonglistType song {};
  song.id = 8001;
  song.mid = mid;
  song.title = mid == "qa-14" && !latest_title.empty() ? latest_title : "本地测试曲 " + mid;
  song.interval = 30;
  song.singer.push_back({ .name = "测试乐队" });
  return song;
}

/**
 * 替代历史列表的单曲请求，保持离线回归不访问网络。
 * @param mid 本地测试标识
 * @return 歌曲详情
 */
qqmusic_api::Async<std::optional<SonglistType>> lookup_history(std::string mid) {
  co_return history_song(mid);
}

/** 验证历史表只存标识，详情按需读取且与请求完成的顺序无关。 */
void check_history() {
  auto &db = *sqlite::instance();
  check(
    db.query_integer(
      "SELECT count(*) FROM pragma_table_info('user') "
      "WHERE name='refreshed_at' AND type='INTEGER' AND [notnull]=1 AND dflt_value='0'"
    ) == 1,
    "account refresh time defaults to zero"
  );
  check(
    db.query_text("SELECT group_concat(name) FROM pragma_table_info('recent_track')")
      == "seq,owner,mid,played_at",
    "history stores only the song MID and playback context"
  );
  db.execute("SAVEPOINT verify_history");
  store::remember("user-B", "T-0");
  for (int i = 0; i < 502; ++i) {
    store::remember("user-A", std::format("T-{}", i));
  }
  store::remember("user-A", "T-52");
  store::remember("user-A", "");
  const auto result = store::recent("user-A");
  check(
    result.size() == 500 && result.front().mid == "T-52" && result[1].mid == "T-501"
      && result.back().mid == "T-2",
    "recent de-duplication, reordering, limit"
  );
  check(
    store::recent("user-B").size() == 1 && store::recent("user-C").empty(), "per-user isolation"
  );
  auto &account = store::user_profile_store->account;
  const auto previous = std::exchange(account, "user-A");
  int calls = 0;
  FavoriteFixture delay;
  delay.hold = true;
  player::PlaylistSource source(
    [&](std::string mid) -> qqmusic_api::Async<std::optional<SonglistType>> {
      ++calls;
      if (mid == "T-52") co_await FavoriteFixture::Pause { delay };
      if (mid == "T-501") co_return history_song("wrong-mid");
      if (mid == "T-500") throw std::runtime_error("offline");
      co_return history_song(mid);
    }
  );
  source.load_more();
  source.load_more();
  check(
    wait_for([&] {
      return calls == 5;
    }) && source.busy(),
    "only five homepage requests in flight"
  );
  delay.release();
  check(
    wait_for([&] {
      return !source.busy();
    }) && source.size() == 5
      && source.more(),
    "home preview loads only five details"
  );
  check(
    source.find_song("T-52") == 0 && source.songs().front().id == 8001
      && source.find_song("T-501") == 1 && source.find_song("T-500") == 2
      && !source.find_song("wrong-mid") && !source.find_song("T-511"),
    "history order and detail failures"
  );
  source.load_more();
  check(
    wait_for([&] {
      return !source.busy();
    }) && source.size() == 15
      && calls == 15 && source.songs()[5].mid == "T-497",
    "history pagination preserves the MID cursor"
  );
  account = previous;
  db.execute("ROLLBACK TO verify_history");
  db.execute("RELEASE verify_history");
}

void check_logged_out_profile() {
  auto &db = *sqlite::instance();
  auto &profile = *store::user_profile_store;
  db.execute("SAVEPOINT offline_profile");
  db.execute(
    "INSERT INTO user (qq,cookie,expires_at) VALUES "
    "('qa-older','test-only',0),('qa-signed-out','',0)"
  );
  profile.status_text = "pending";
  profile.reload();
  check(
    wait_for([&] {
      return profile.status_text.get() != "pending";
    }) && profile.status.get() == LoginStatus::LoggedOut
      && !profile.logged_in.get() && profile.account.empty(),
    "logout is preserved across launches even with older accounts"
  );
  db.execute("ROLLBACK TO offline_profile");
  db.execute("RELEASE offline_profile");
}

void check_playback(MainWindow &window) {
  write_silence();
  auto &audio = player::bass24_player();
  auto &state = music::library();
  state.has_song = false;
  SongInfo sample {
    .title = "日落之前", .artist = "沿岸乐队", .album_name = "穿过群山", .duration = 30
  };
  audio.play_song(sample, std::filesystem::absolute("silence.wav"), player::AudioQuality::standard);
  wait_for([&] {
    return audio.state() != player::PlaybackState::loading;
  });
  check(
    audio.state() == player::PlaybackState::playing && std::abs(audio.duration() - 30.) < .2
      && state.has_song.get(),
    "BASS opens local silent PCM"
  );
  if (audio.state() == player::PlaybackState::playing) {
    audio.pause();
    check(
      audio.state() == player::PlaybackState::paused && !state.playing.get(),
      "pause reflected in Vue"
    );
    check(audio.seek(12.) && std::abs(audio.position() - 12.) < .2, "seek");
    audio.play();
    check(audio.state() == player::PlaybackState::playing && state.playing.get(), "resume");
  }
  settle(window);
  click(window, 573, 681);
  check(!state.playing.get(), "Vue transport pauses");
  click(window, 573, 681);
  check(state.playing.get(), "Vue transport resumes");
  const auto original_volume = audio.volume();
  const auto popup = [&]() -> ui::Widget * {
    for (auto *overlay : window.overlays())
      if (
        overlay->visible() && std::abs(overlay->width() - 48) < 1
        && std::abs(overlay->height() - 142) < 1
      )
        return overlay;
    return nullptr;
  };
  click(window, 674, 681);
  auto *volume = popup();
  check(volume != nullptr, "open anchored volume popup");
  if (volume) {
    snap(window, "volume");
    click(window, volume->x() + 24, volume->y() + 60);
    check(std::abs(audio.volume() - .5f) < .05f, "volume drag updates playback");
    escape(window);
    check(!popup(), "Escape dismisses popup");
    click(window, 674, 681);
    check(popup() == volume, "Vue model resets and reuses the popup on reopen");
    click(window, 189, 510);
    check(!popup(), "outside click closes popup");
    audio.set_volume(original_volume);
  }
  click(window, 60, 695);
  check(state.detail.get(), "open playing detail using the cover");
  snap(window, "detail");
  click(window, 827, 675);
  check(audio.state() == player::PlaybackState::paused, "Vue detail pauses the playing track");
  click(window, 332, 593);
  check(std::abs(audio.position() - 7.5) < .8, "Vue detail seeks with its native timeline");
  const auto shuffled = state.random_order.get();
  click(window, 656, 675);
  check(state.random_order.get() != shuffled, "Vue detail changes playback order");
  click(window, 656, 675);
  click(window, 827, 675);
  check(state.playing.get(), "Vue detail resumes");
  click(window, 39, 20);
  check(!state.detail.get(), "Vue title bar collapses the detail");
  click(window, 60, 695);
  check(state.detail.get(), "reopen detail without a duplicate player");
  window.on_resize(510, 615);
  snap(window, "small-detail");
  window.on_key_release(platform::Key::Escape, {});
  settle(window);
  check(!state.detail.get(), "collapse with Esc");
  window.on_resize(1080, 740);
  audio.stop();
  check(audio.state() == player::PlaybackState::stopped, "stop");
}

int count_labels(const ui::Widget &widget, std::string_view text) {
  if (!widget.visible()) return 0;
  int n = 0;
  if (const auto *label = dynamic_cast<const ui::components::Label *>(&widget)) {
    n = label->text().starts_with(text) ? 1 : 0;
  }
  for (const auto *child : widget.children()) n += count_labels(*child, text);
  return n;
}

struct ListFrame {
  ui::components::ScrollArea *view = nullptr;
  float top = 0;
  float height = 0;
  bool operator==(const ListFrame &) const = default;
};

// 大于侧栏宽度的可见滚动区即当前页的列表。累加父级坐标，检查真实裁剪边界。
ListFrame list_frame(ui::Widget &node, float top = 0) {
  if (!node.visible()) return {};
  top += node.y();
  if (auto *view = dynamic_cast<ui::components::ScrollArea *>(&node); view && view->width() > 300)
    return { view, top, view->height() };
  for (auto *child : node.children()) {
    auto found = list_frame(*child, top);
    if (found.view) return found;
  }
  return {};
}

ui::components::Sparkline *first_chart(ui::Widget &node) {
  if (auto *chart = dynamic_cast<ui::components::Sparkline *>(&node)) return chart;
  for (auto *child : node.children()) {
    if (auto *chart = first_chart(*child)) return chart;
  }
  return nullptr;
}

void check_monitor() {
  auto &model = music::monitor_model();
  {
    PerformanceWindow monitor;
    check(profiling::render_stats->monitoring(), "monitor starts real sampling");
    settle(monitor);
    check(
      count_labels(monitor.content(), "应用 FPS") == 1, "native monitor mounts the Vue dashboard"
    );
  }
  check(
    !profiling::render_stats->monitoring() && model.samples.get().empty() && model.series.empty(),
    "monitor releases timer and history on close"
  );

  // 独立挂载相同的 Vue 入口，避免后台定时采样干扰确定性的读数。
  ui::Window panel(420, 680, "采样测试");
  panel.content().set_layout(new ui::layout::LayersLayout());
  ui::dsl::mount_into(panel.content(), views::pages::performance::create_performance());
  profiling::RenderSnapshot sample;
  sample.loop_fps = 60.;
  sample.total_fps = 90.;
  sample.total_cpu_percent = 9.4;
  sample.total_gpu_percent = 12.6;
  for (const auto *title : { "Yuri Music", "桌面歌词", "渲染性能" }) {
    auto &row = sample.windows.emplace_back();
    row.id = sample.windows.size();
    row.title = title;
    row.width = row.id == 1 ? 1080 : 420;
    row.height = row.id == 1 ? 740 : 680;
    row.active = row.id < 3;
    row.fps = row.id == 1 ? 60. : 30.;
    row.frame_ms = row.id == 1 ? 2.37 : 9.4;
    row.max_frame_ms = row.frame_ms + 4.;
    row.cpu_percent = row.id == 1 ? 8.2 : 1.2;
    if (row.id == 1) {
      row.gpu_ms = 1.7;
      row.gpu_percent = 12.6;
    }
    for (int i = 0; i < 60; ++i)
      row.history.push_back(
        static_cast<float>(row.frame_ms + std::sin(i * 1.1) + (i % 16 == 0 ? 4. : 0.))
      );
  }
  model.update(sample);
  snap(panel, "performance");
  auto *chart = first_chart(panel.content());
  const auto frame = list_frame(panel.content());
  check(
    chart && count_labels(panel.content(), "60.0 FPS") == 1
      && count_labels(panel.content(), "不可用") == 2,
    "window readings and unavailable GPUs are displayed"
  );
  panel.on_pointer_axis(110, 294, 0, -3.f);
  settle(panel);
  const auto offset = frame.view ? frame.view->scroll_offset() : 0.f;
  sample.windows.front().fps = 54.;
  sample.windows.front().history.back() = 11.f;
  model.update(sample);
  settle(panel);
  check(
    first_chart(panel.content()) == chart && count_labels(panel.content(), "54.0 FPS") == 1
      && model.series.at("1").get().back() == 11.f,
    "a same-key sample updates labels and curve without rebuilding the card"
  );
  check(
    frame.view && offset > 0 && list_frame(panel.content()) == frame
      && frame.view->scroll_offset() == offset,
    "sampling keeps the monitor scroll anchor"
  );
  std::swap(sample.windows[0], sample.windows[1]);
  model.update(sample);
  check(first_chart(panel.content()) != chart, "monitor cards follow key order");
  sample.windows.erase(sample.windows.begin());
  model.update(std::move(sample));
  check(
    first_chart(panel.content()) == chart && !model.series.contains("2")
      && model.series.size() == 2,
    "removing a window releases its own history and preserves other cards"
  );
  model.clear();
  check(
    !first_chart(panel.content()) && model.series.empty(),
    "clearing the dashboard unmounts all rows"
  );
}

bool reaches_player(MainWindow &window) {
  const auto frame = list_frame(window.content());
  return frame.view && frame.top + frame.height == window.content_height() - 90.f;
}

void check_page_append(MainWindow &window) {
  auto &state = music::library();
  const auto frame = list_frame(window.content());
  check(reaches_player(window), "song viewport runs to the top of the player");
  if (!frame.view) return;
  const auto old_limit = frame.view->max_scroll();
  const auto remaining = old_limit - frame.view->scroll_offset() - 8 * 64.f;
  window.on_pointer_axis(600, 250, 0, -remaining / 40.f);
  window.on_pointer_leave();
  settle(window);
  const auto offset = frame.view->scroll_offset();
  const auto anchored = [&] {
    return list_frame(window.content()) == frame && frame.view->scroll_offset() == offset;
  };
  check(offset == old_limit - 8 * 64.f, "wheel reaches the last eight rows");
  const auto before = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  state.busy = true;
  settle(window);
  check(
    anchored() && !count_labels(window.content(), "正在加载更多"),
    "pending page does not insert a footer or shrink the viewport"
  );
  state.tracks.update([](auto &rows) {
    for (int i = 201; i <= 250; ++i) {
      const auto id = std::to_string(i);
      rows.push_back({ id, "雾中来信 " + id, "沿岸乐队", "飞越山间", "", "03:15" });
    }
  });
  state.busy = false;
  settle(window);
  check(
    anchored() && frame.view->max_scroll() == old_limit + 50 * 64.f,
    "appending 50 tracks changes only the scroll limit"
  );
  const auto after = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  // 排除右侧滚动条。新增数据在视口之外，当前可见行应逐像素一致。
  bool same = before && after;
  for (int y = static_cast<int>(frame.top); same && y < frame.top + frame.height; ++y) {
    const auto start = (y * 1080 + 220) * 4;
    same = std::ranges::equal(
      before->pixels().subspan(start, 804 * 4), after->pixels().subspan(start, 804 * 4)
    );
  }
  check(same, "visible songs are pixel-identical across pagination");
  state.notice = "暂时无法获取歌曲，请重试";
  snap(window, "page-retry");
  check(anchored(), "page retry keeps the same visible rows");
  state.notice.set({});
  window.on_pointer_axis(600, 250, 0, -17);
  state.dark = false;
  snap(window, "scroll-light");
  check(
    list_frame(window.content()) == frame && frame.view->scroll_offset() > old_limit,
    "wheel passes the former last row without a reset"
  );
  state.dark = true;
  settle(window);
}

void check_queue(MainWindow &window) {
  auto &state = music::library();
  auto &db = *sqlite::instance();
  auto &audio = player::bass24_player();
  auto &queue = player::playlist_player();
  db.execute("SAVEPOINT offline_queue");
  std::filesystem::copy_file(
    "silence.wav", "cache/offline.wav", std::filesystem::copy_options::overwrite_existing
  );
  bool local_files = true;
  for (int i = 0; i < 15; ++i) {
    const std::string id = std::format("qa-{}", i);
    db.execute(
      "INSERT OR REPLACE INTO song_cache (mid,format,file_name) VALUES (?,?,'offline.wav')",
      { id, qqmusic_api::song::m4a_format.e }
    );
    local_files &= !player::song_cache->find(id, qqmusic_api::song::m4a_format).empty();
    store::remember("", id);
  }
  if (!local_files) throw std::runtime_error("local media fixtures missing");
  state.visit("recent", true);
  check(
    wait_for([&] {
      return !state.busy.get();
    }) && state.tracks.get().size() == 15
      && state.highlights.get().size() == 5,
    "recent list + five home previews"
  );
  snap(window, "recent");
  latest_title = "最新记录";
  click(window, 1027.f, 86.f);
  check(
    wait_for([&] {
      return !state.busy.get() && state.tracks.get().size() == 15
             && state.tracks.get().front().title == latest_title;
    }) && (!audio.current_song() || audio.current_song()->mid.empty()),
    "refresh click reloads current list without playing it"
  );
  settle(window);
  auto playing = [&](std::string_view mid) {
    return wait_for(
      [&] {
        return state.playing_mid.get() == mid && state.playing.get() && !state.busy.get();
      },
      2
    );
  };
  click(window, 357.f, 178.f);
  check(playing("qa-14"), "pointer selects cached recent track");
  snap(window, "recent-playing");
  right_click(window, 357, 243);
  check(visible_menu(window) && playing("qa-14"), "context click only opens the menu");
  escape(window);
  check(!visible_menu(window) && state.route.get() == "recent", "Escape closes only the menu");
  right_click(window, 357, 243);
  click(window, 357, 371);
  check(
    !visible_menu(window) && playing("qa-14"), "outside press closes without playing another row"
  );
  right_click(window, 357, 243);
  right_click(window, 445, 305);
  auto *menu = visible_menu(window);
  check(menu && menu->x() == 445.f && menu->y() == 305.f, "right click retargets the next row");
  if (menu) {
    window.on_pointer_motion(menu->x() + 58, menu->y() + 24);
    snap(window, "context-menu");
    click(window, menu->x() + 58, menu->y() + 24);
  }
  check(!visible_menu(window) && playing("qa-14"), "menu action does not interrupt playback");
  queue.next();
  check(playing("qa-12"), "queued track plays first");
  queue.previous();
  check(playing("qa-14"), "queue previous");
  state.visit("home");
  settle(window);
  right_click(window, 340, 603);
  check(visible_menu(window) && playing("qa-14"), "home preview uses the same row menu");
  escape(window);
  queue.next();
  check(playing("qa-12"), "forward after previous, independent of page");
  queue.next();
  check(playing("qa-13"), "resume source after queued entry");
  check(
    queue.history() == std::vector<std::string> { "qa-14", "qa-12", "qa-13" },
    "playback path preserves MID order across queued tracks and page switches"
  );
  queue.set_random(true);
  queue.next();
  check(
    wait_for([&] {
      return state.playing.get() && state.playing_mid.get() != "qa-13";
    }),
    "shuffle avoids repeats"
  );
  queue.set_random(false);
  // 真实鼠标事件驱动刷歌，音源仅使用本地静音样本。
  state.visit("radio");
  state.login_needed = false;
  std::vector<SongInfo> radio_tracks;
  for (const auto &row : store::recent("")) {
    radio_tracks.push_back(SongInfo::from_api(history_song(row.mid)));
  }
  auto radio =
    std::make_shared<player::PlaylistSource>(std::move(radio_tracks), player::Feed::Radio);
  state.set_list(radio);
  settle(window);
  click(window, 630, 286);
  check(playing(radio->songs()[0].mid), "tap starts displayed radio track");
  const auto swipe = [&](float x) {
    window.on_pointer_motion(630, 286);
    window.on_pointer_button(ui::MouseButton::Left, true, 630, 286);
    window.on_pointer_motion(x, 286);
    window.on_pointer_button(ui::MouseButton::Left, false, x, 286);
    settle(window);
  };
  swipe(500);
  check(playing(radio->songs()[1].mid), "swipe left advances");
  swipe(772);
  check(playing(radio->songs()[0].mid), "swipe right returns");
  click(window, 240, 286);
  check(state.playing.get(), "tap outside the sleeve is ignored");
  window.on_key_release(platform::Key::Space, {});
  check(!state.playing.get(), "space pauses radio");
  window.on_key_release(platform::Key::Right, {});
  check(playing(radio->songs()[1].mid), "right arrow advances radio");
  state.dislike();
  check(!fixture.dislikes, "guest feedback never writes");
  state.visit("home");
  auto &profile = *store::user_profile_store;
  profile.account = "offline-discovery";
  profile.logged_in = true;
  wait_for([&] {
    return state.favorites.ready();
  });
  auto discovery_songs = radio->songs();
  for (std::size_t i = 0; i < discovery_songs.size(); ++i) discovery_songs[i].id = 91001 + i;
  auto radar = std::make_shared<player::PlaylistSource>(discovery_songs, player::Feed::Radar);
  auto stream = std::make_shared<player::PlaylistSource>(discovery_songs, player::Feed::Radio);
  state.route = "radio";
  state.panel = "radio";
  state.set_list(stream);
  state.route = "mix";
  state.set_list(radar);
  settle(window);
  const auto &songs = radar->songs();
  snap(window, "recommend");
  click(window, 630, 585);
  check(
    playing(songs[0].mid) && queue.source() == radar && state.radio_current.get(),
    "center play starts suggested songs"
  );
  click(window, 682, 71);
  check(
    !state.radio_current.get() && state.radio_mid.get() == state.playing_mid.get()
      && queue.source() == radar,
    "a matching song in the other mode remains a preview"
  );
  click(window, 579, 71);
  check(state.radio_current.get(), "returning to the playing mode restores its pause button");
  click(window, 696, 585);
  check(playing(songs[1].mid), "suggested next");
  click(window, 682, 71);
  check(
    state.route.get() == "radio" && state.radio_mid.get() == songs[0].mid && queue.source() == radar
      && state.playing_mid.get() == songs[1].mid,
    "tab switch keeps independent previews and playback"
  );
  click(window, 579, 71);
  check(
    state.route.get() == "mix" && state.radio_mid.get() == songs[1].mid, "restore radar cursor"
  );
  fixture.hold = true;
  click(window, 500, 583);
  click(window, 500, 583);
  check(
    fixture.dislikes == 1 && fixture.rejected_id == 91002 && fixture.key == songs[1].mid
      && fixture.account == "offline-discovery" && state.feedback_pending.get()
      && state.radio_mid.get() == songs[1].mid,
    "one pending feedback per song"
  );
  fixture.release();
  check(
    playing(songs[2].mid) && !state.feedback_pending.get() && !fixture.writes,
    "confirmed dislike skips once without changing favorites"
  );
  click(window, 559, 583);
  check(playing(songs[0].mid), "previous skips a rejected history entry");
  click(window, 696, 583);
  check(playing(songs[2].mid), "forward skips a rejected history entry");
  click(window, 681, 72);
  click(window, 696, 583);
  check(
    playing(songs[2].mid) && queue.source() == stream && state.radio_mid.get() == songs[2].mid
      && !radio->ignored(songs[1].mid),
    "both recommendations share feedback without changing unrelated queues"
  );
  fixture.fail = true;
  click(window, 500, 583);
  check(
    wait_for([&] {
      return !state.feedback_pending.get();
    }) && playing(songs[2].mid)
      && !stream->ignored(songs[2].mid),
    "failed dislike keeps current song"
  );
  fixture.fail = false;
  fixture.hold = true;
  click(window, 500, 583);
  click(window, 696, 583);
  check(
    fixture.dislikes == 3 && fixture.key == songs[2].mid && !state.feedback_pending.get()
      && state.radio_mid.get() == songs[3].mid,
    "feedback belongs to the previous preview"
  );
  check(playing(songs[3].mid), "manual next while feedback pending");
  fixture.release();
  // 新歌已经在播放，必须等旧请求回到 UI 线程后再断言，不能仅等待播放状态。
  check(
    wait_for([&] {
      return stream->ignored(songs[2].mid);
    }) && playing(songs[3].mid)
      && state.radio_mid.get() == songs[3].mid,
    "late confirmation cannot skip a different track"
  );
  fixture.hold = true;
  click(window, 500, 583);
  state.visit("home");
  profile.account.clear();
  profile.logged_in = false;
  fixture.release();
  settle(window);
  check(
    !stream->ignored(songs[3].mid) && !state.feedback_pending.get(),
    "logout invalidates late feedback"
  );
  window.on_key_release(platform::Key::Space, {});
  check(
    !audio.current_song() && !state.playing.get() && !state.has_song.get() && !queue.source(),
    "logout clears the queue and source"
  );
  queue.enqueue_next(radio->songs().front());
  queue.set_source({});
  queue.next();
  check(queue.history().empty() && !audio.current_song(), "clear pending songs without a source");
  // 注销后没有选曲和播放源，此时点击首页最近播放的菜单不能直接起播。
  settle(window);
  if (!wait_for([&] {
        return !state.highlights.get().empty();
      }))
    throw std::runtime_error("guest preview not restored");
  settle(window);
  const auto target = state.highlights.get().at(0).mid;
  right_click(window, 345, 603);
  if (auto *menu = visible_menu(window)) click(window, menu->x() + 48, menu->y() + 24);
  check(!audio.current_song() && !queue.source(), "enqueue while idle does not start playback");
  queue.next();
  check(playing(target), "explicit next starts the queued home preview without a source");
  check(queue.history() == std::vector<std::string> { target }, "queued MID without a source");
  queue.set_source({});
  check(queue.history().empty(), "clear playback path without a source");
  audio.clear();
  db.execute("ROLLBACK TO offline_queue");
  db.execute("RELEASE offline_queue");
}

void check_desktop() {
  if (!ui::supports_multiple_windows()) return;
  LyricsWindow lyrics;
  settle(lyrics);
  auto *panel = dynamic_cast<LyricsPanel *>(lyrics.content().children().front());
  check(panel && panel->width() > 0 && panel->height() > 0, "Vue desktop lyric host measures ink");
  if (!panel) return;
  snap(lyrics, "desktop-ink");
  std::vector<platform::InputRect> areas;
  panel->collect_hit_areas(areas);
  check(!areas.empty(), "desktop ink supplies native input regions");
  const auto x = panel->x() + panel->width() * .5f;
  const auto y = panel->y() + panel->height() * .5f;
  if (!areas.empty()) {
    const auto &area = areas.front();
    for (float px = 1; px < area.width && !music::library().lyric_tools.get(); px += 2)
      for (float py = 1; py < area.height && !music::library().lyric_tools.get(); py += 2)
        lyrics.on_pointer_motion(area.x + px, area.y + py);
  }
  settle(lyrics);
  check(music::library().lyric_tools.get(), "desktop hover over ink reveals both arrows");
  snap(lyrics, "desktop-lyrics");
  right_click(lyrics, x, y);
  check(visible_menu(lyrics), "Vue desktop lyric context menu");
  if (auto *menu = visible_menu(lyrics)) {
    snap(lyrics, "desktop-menu");
    const auto width = panel->width();
    click(lyrics, menu->x() + 44, menu->y() + 20);
    check(
      panel->width() > width && !visible_menu(lyrics), "font menu item resizes native lyric ink"
    );
  }
  lyrics.on_pointer_leave();
  check(!music::library().lyric_tools.get(), "desktop leave restores click-through");
}

void exercise(MainWindow &window) {
  auto &state = music::library();
  state.dark = true;
  window.on_resize(1080, 740);
  snap(window, "home");
  const auto home = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  check(
    home && std::abs(int(home->pixels()[(10 * 1080 + 36) * 4]) - 0x49) <= 2,
    "title avatar uses the theme on first paint"
  );
  window.on_pointer_motion(651.f, 230.f);
  snap(window, "hover");
  click(window, 651.f, 230.f);
  check(state.route.get() == "daily", "daily card");
  snap(window, "daily");
  state.visit("recent");
  snap(window, "recent-empty");
  state.visit("home");
  window.on_pointer_leave();
  settle(window);
  ui::style::set_prefers_reduced_motion(false);
  window.on_pointer_motion(45.f, 659.f);
  window.on_pointer_button(ui::MouseButton::Left, true, 45.f, 659.f);
  window.on_pointer_button(ui::MouseButton::Left, false, 45.f, 659.f);
  check(!state.dark.get() && !store::setting_store->dark.get(), "theme toggle persists");
  ui::seek_animations(window, 360.);
  const auto transition = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  check(transition && transition->save_png("transition.png"), "theme mid-frame");
  if (transition) {
    check(
      transition->pixels()[(680 * 1080 + 10) * 4] > 190
        && transition->pixels()[(85 * 1080 + 985) * 4] < 100,
      "dark circle recedes towards the top right"
    );
  }
  window.on_pointer_leave();
  snap(window, "light");
  const auto light = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  check(light && light->pixels()[(85 * 1080 + 985) * 4] > 190, "theme transition ends");
  state.dark = true;
  ui::seek_animations(window, 360.);
  const auto expand = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  check(expand && expand->save_png("theme-expand.png"), "dark theme expands from top right");
  auto edge = [](const auto &image, int x) {
    for (int y = 0; y < 740; ++y)
      if (image->pixels()[(y * 1080 + x) * 4] > 180) return y;
    return 740;
  };
  if (expand && transition) {
    const auto compare = [&](const auto &a, const auto &b) {
      int mismatch = 0;
      // 避开插画和文字，以左右两侧的背景条检测边界重合。
      for (int y = 9; y < 730; y += 4)
        for (int x : { 8, 193, 208, 1051, 1072 }) {
          const auto p = (y * 1080 + x) * 4;
          mismatch += std::abs(int(a->pixels()[p]) - int(b->pixels()[p])) > 24;
        }
      return mismatch < 6;
    };
    check(
      edge(expand, 1072) > 644 && edge(expand, 1072) < 670 && compare(expand, transition),
      "both directions share corner, radius and easing"
    );
    state.dark = false;
    const auto reverse = ui::capture(window, ui::theme::theme().colors.page, 1.f);
    check(reverse && compare(expand, reverse), "in-flight theme reversal preserves the boundary");
    ui::seek_animations(window, 200.);
    const auto retreat = ui::capture(window, ui::theme::theme().colors.page, 1.f);
    check(
      retreat && edge(retreat, 1072) < edge(expand, 1072) - 90,
      "reversed animation moves back to the same corner"
    );
    settle(window);
  }
  ui::style::set_prefers_reduced_motion(true);
  state.dark = true;
  const auto immediate = ui::capture(window, ui::theme::theme().colors.page, 1.f);
  check(
    immediate && immediate->pixels()[(85 * 1080 + 985) * 4] < 100,
    "reduced motion bypasses the transition"
  );
  state.dark = false;
  ui::style::set_prefers_reduced_motion(std::nullopt);
  window.on_resize(630, 540);
  snap(window, "compact");
  window.on_pointer_motion(30, 123);
  snap(window, "tooltip");
  window.on_pointer_leave();
  for (int pass = 0; pass < 6; ++pass) {
    state.dark = !state.dark.get();
    ui::seek_animations(window, 60.);
  }
  state.dark = true;
  store::setting_store->dark = true;
  window.on_resize(1080, 740);
  state.visit("daily");
  state.login_needed = false;
  state.notice = "暂时无法连接，请稍后重试";
  snap(window, "retry");
  state.notice.set({});
  std::vector<music::Track> demo;
  for (int i = 1; i <= 200; ++i) {
    const std::string id = std::to_string(i);
    demo.push_back({ id, "雾中来信 " + id, "沿岸乐队", "飞越山间", "", "03:15" });
  }
  state.tracks = demo;
  state.highlights = std::vector<music::Track>(demo.begin(), demo.begin() + 5);
  state.song = demo[0].title;
  state.artist = demo[0].artist;
  state.playing_mid = demo[0].mid;
  state.has_song = true;
  snap(window, "tracks");
  const auto mounted = count_labels(window.content(), "雾中来信");
  check(mounted >= 8 && mounted < 20, "200 rows materialize only the viewport and overscan");
  check(
    std::ranges::none_of(
      window.overlays(),
      [](auto *widget) {
        return dynamic_cast<ui::components::ContextMenu *>(widget) != nullptr;
      }
    ),
    "200 rows allocate no menus before right click"
  );
  right_click(window, 320, 179);
  check(visible_menu(window) != nullptr, "lazy row owns a context menu");
  window.on_pointer_axis(600.f, 250.f, 0.f, -9.f);
  snap(window, "scrolled");
  check(!visible_menu(window), "scrolling the list dismisses the menu");
  check(
    count_labels(window.content(), "雾中来信 1") == 0
      || count_labels(window.content(), "雾中来信 14") > 0,
    "lazy scroll changes mounted keys"
  );
  check_page_append(window);
  right_click(window, 300, 242);
  check(visible_menu(window) != nullptr, "a newly materialized row can open its menu");
  // 两页共享同一组件，但滚动位置与首行快照以路由键隔离。
  state.visit("daily");
  state.login_needed = false;
  demo.resize(30);
  demo.front().title = "在日出之前";
  demo.front().artist = "南风";
  demo.front().album = "凌晨四点";
  state.tracks = demo;
  snap(window, "daily-loaded");
  check(!visible_menu(window), "page change releases the old row menu");
  check(count_labels(window.content(), "在日出之前") == 1, "keyed route returns to the first row");
  demo.front().title = "经过海岸线";
  state.tracks = demo;
  settle(window);
  check(
    count_labels(window.content(), "经过海岸线") == 1
      && count_labels(window.content(), "在日出之前") == 0,
    "same-key row updates its record"
  );
  window.on_resize(464, 470);
  snap(window, "small");
  check(reaches_player(window), "narrow song viewport meets the player");
  state.has_song = false;
  settle(window);
  const auto no_player = list_frame(window.content());
  check(
    no_player.view && no_player.top + no_player.height == window.content_height(),
    "song viewport reaches the window edge without a player"
  );
  state.has_song = true;
  state.visit("albums");
  state.albums = std::vector<music::Album> { { "01", "", "星星入海", "沿岸乐队", "12 首" },
                                             { "02", "", "周末的雨", "青川", "5 首" } };
  snap(window, "small-albums");
  window.on_resize(1080, 740);
  snap(window, "albums");
  const auto album_frame = list_frame(window.content());
  check(reaches_player(window), "album viewport meets the player");
  state.notice = "暂时无法获取专辑，请重试";
  settle(window);
  check(list_frame(window.content()) == album_frame, "album retry preserves viewport height");
  state.notice.set({});
  settle(window);
  click(window, 342, 206);
  check(state.route.get() == "album" && state.title.get() == "星星入海", "open album row");
  click(window, 232, 84);
  check(state.route.get() == "albums", "back to saved albums");
  state.visit("home");
  settle(window);
  click(window, 620, 426);
  check(
    state.panel.get() == "radio" && state.route.get() == "mix", "home opens suggested songs first"
  );
  settle(window);
  snap(window, "discover-guest");
  click(window, 676, 72);
  check(
    state.panel.get() == "radio" && state.route.get() == "radio", "top tab selects continuous radio"
  );
  state.login_needed = false;
  state.radio_mid = demo[0].mid;
  state.radio_artist = demo[0].artist;
  state.radio_title = demo[0].title;
  state.radio_album = demo[0].album;
  window.on_pointer_leave();
  snap(window, "radio");
  click(window, 89, 176);
  check(
    state.route.get() == "mix" && state.panel.get() == "radio",
    "one sidebar entry returns to the default recommendation mode"
  );
  state.login_needed = false;
  window.on_pointer_leave();
  snap(window, "discovery");
  state.dark = false;
  snap(window, "discovery-light");
  click(window, 677, 71);
  state.login_needed = false;
  window.on_pointer_leave();
  snap(window, "radio-light");
  state.dark = true;
  window.on_resize(464, 470);
  snap(window, "small-radio");
  window.on_resize(1080, 740);
  state.panel = "account";
  snap(window, "account");
  state.visit("home");
  snap(window, "home-full");
  check_playback(window);
  check_queue(window);
  check_favorites(window);
  for (int i = 0; i < 10; ++i) {
    for (auto dest : { "daily", "mix", "recent", "radio", "favorites", "albums", "home" }) {
      state.visit(dest);
      settle(window);
    }
  }
  check(
    state.route.get() == "home" && count_labels(window.content(), "每日推荐") == 2,
    "70 route switches preserve a single home view"
  );
}

} // namespace

int main(int argc, char **argv) {
  const bool bench = argc == 2 && std::string_view(argv[1]) == "--bench";
  const bool stress = argc == 2 && std::string_view(argv[1]) == "--memory-stress";
  const bool memory = stress || (argc == 2 && std::string_view(argv[1]) == "--memory");
  const auto *profile_path = std::getenv("YURI_MUSIC_TEST_PROFILE");
  report.open(
    memory       ? "usage.log" :
    bench        ? "bench.log" :
    profile_path ? "metadata.log" :
                   "offline.log"
  );
  report
    << (bench        ? "Rendering benchmark" :
        profile_path ? "Checking metadata" :
                       "Offline regression")
    << std::endl;
  try {
    std::filesystem::copy(
      "../resources",
      "resources",
      std::filesystem::copy_options::recursive | std::filesystem::copy_options::update_existing
    );
    Application::create([profile_path, bench, memory, stress](const Application &) {
      report << "application" << std::endl;
      injector->add_singleton(new music::ArtworkCache());
      injector->add_singleton(new music::StageModel());
      injector->add_singleton(new music::MonitorModel());
      injector->add_singleton(new music::Library(
        profile_path || bench || memory ? music::FavoriteApi {} : fixture.api(),
        fixture.feedback_api(),
        profile_path ? player::SongLookup {} : lookup_history
      ));
      if (memory) {
        check_memory(profile_path, stress);
      } else if (bench) {
        run_benchmark();
      } else if (profile_path) {
        check_live_metadata(profile_path);
      } else {
        check_discovery();
        check_history();
        check_logged_out_profile();
        check_token_refresh();
        report << "window" << std::endl;
        MainWindow window;
        check_desktop();
        check_monitor();
        exercise(window);
        report << "destruction" << std::endl;
      }
      injector->remove_service<music::Library>();
      injector->remove_service<music::MonitorModel>();
      injector->remove_service<music::StageModel>();
      injector->remove_service<music::ArtworkCache>();
    });
  } catch (const std::exception &e) {
    report << "Exception " << (profile_path ? "metadata verification" : e.what()) << std::endl;
    return 2;
  }
  report << "done" << std::endl;
  return failures ? 1 : 0;
}
