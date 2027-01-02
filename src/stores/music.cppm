export module music;

import std;
import yuri.ui;
import yuri.core;
import player;
import store;
export import music.library;

using namespace yuri;

export namespace music {

// 对模板只开放只读属性。状态引用在挂载时取得一次，后续直接由 Property 发出变化通知。
const ui::Property<std::string> &route() {
  return library().route;
}

const ui::Property<std::string> &panel() {
  return library().panel;
}

const ui::Property<std::string> &title() {
  return library().title;
}

const ui::Property<std::string> &subtitle() {
  return library().subtitle;
}

const ui::Property<std::string> &notice() {
  return library().notice;
}

const ui::Property<std::string> &cover() {
  return library().cover;
}

const ui::Property<std::string> &album_name() {
  return library().album_name;
}

const ui::Property<bool> &fetching() {
  return library().fetching;
}

const ui::Property<std::string> &artist() {
  return library().artist;
}

const ui::Property<std::string> &song() {
  return library().song;
}

const ui::Property<std::string> &playing_mid() {
  return library().playing_mid;
}

const ui::Property<std::string> &radio_title() {
  return library().radio_title;
}

const ui::Property<std::string> &radio_artist() {
  return library().radio_artist;
}

const ui::Property<std::string> &radio_album() {
  return library().radio_album;
}

const ui::Property<bool> &radio_current() {
  return library().radio_current;
}

const ui::Property<bool> &feedback_pending() {
  return library().feedback_pending;
}

const ui::Property<std::string> &radio_cover() {
  return library().radio_cover;
}

const ui::Property<std::string> &radio_mid() {
  return library().radio_mid;
}

const ui::Property<std::string> &greeting() {
  return library().greeting;
}

const ui::Property<std::string> &calendar() {
  return library().calendar;
}

const ui::Property<bool> &busy() {
  return library().busy;
}

const ui::Property<bool> &login_needed() {
  return library().login_needed;
}

const ui::Property<std::string> &elapsed() {
  return library().elapsed;
}

const ui::Property<std::string> &duration() {
  return library().duration;
}

const ui::Property<std::string> &quality() {
  return library().quality;
}

const ui::Property<std::string> &volume_percent() {
  return library().volume_percent;
}

const ui::Property<bool> &detail() {
  return library().detail;
}

const ui::Property<bool> &muted() {
  return library().muted;
}

const ui::Property<bool> &random_order() {
  return library().random_order;
}

const ui::Property<bool> &lyrics_supported() {
  return library().lyrics_supported;
}

const ui::Property<bool> &playing() {
  return library().playing;
}

const ui::Property<bool> &buffering() {
  return library().buffering;
}

const ui::Property<bool> &short_window() {
  return library().short_window;
}

const ui::Property<bool> &has_song() {
  return library().has_song;
}

const ui::Property<bool> &compact() {
  return library().compact;
}

const ui::Property<bool> &narrow() {
  return library().narrow;
}

const ui::Property<bool> &dark() {
  return library().dark;
}

const ui::Property<bool> &lyrics() {
  return library().lyrics;
}

const ui::Property<std::vector<Track>> &tracks() {
  return library().tracks;
}

const ui::Property<std::vector<Track>> &highlights() {
  return library().highlights;
}

const ui::Property<std::vector<Album>> &albums() {
  return library().albums;
}

const ui::Property<std::string> &nickname() {
  return store::user_profile_store->nick_name;
}

const ui::Property<std::string> &login_status() {
  return store::user_profile_store->status_text;
}

const ui::Property<bool> &signed_in() {
  return store::user_profile_store->logged_in;
}

const ui::Property<std::string> &qr_hint() {
  return library().login.hint;
}

const ui::Property<bool> &scanning() {
  return library().login.pending;
}

/** Vue 只调用有明确副作用的命令，不触碰请求、窗口和播放器对象。 */
void navigate(std::string id) {
  library().visit(std::move(id));
}

void open_album(const std::string &mid) {
  library().open_album(mid);
}

void next_page() {
  library().next_page();
}

void retry() {
  library().refresh();
}

void play_track(const std::string &mid) {
  library().play(mid);
}

void play_all() {
  library().play_first();
}

void toggle_favorite(const std::string &mid) {
  library().toggle_favorite(mid);
}

void enqueue(const std::string &mid) {
  library().play(mid, true);
}

void dislike() {
  library().dislike();
}

void radio_next() {
  library().radio_step(1);
}

void radio_previous() {
  library().radio_step(-1);
}

void radio_play() {
  library().radio_step(0);
}

void previous_track() {
  player::playlist_player().previous();
}

void next_track() {
  player::playlist_player().next();
}

void toggle_playback() {
  player::bass24_player().toggle();
}

void toggle_order() {
  auto &queue = player::playlist_player();
  queue.set_random(!queue.random());
}

void open_detail() {
  library().toggle_detail.emit();
}

void desktop_lyrics() {
  library().toggle_lyrics.emit();
}

void monitor() {
  library().performance.emit();
}

void new_qr() {
  library().login.begin();
}

void logout() {
  store::user_profile_store->logout();
}

void reconnect() {
  store::user_profile_store->reload();
}

void toggle_theme() {
  const auto value = !library().dark.get();
  store::setting_store->dark.set(value);
  library().dark = value;
}

} // namespace music
