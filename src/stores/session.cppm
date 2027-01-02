export module music.session;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import store;
import qq_music_api;

using namespace yuri;

export namespace music {

/** 登录面板关闭后立即取消轮询，所有状态变更回到 UI 线程。 */
class Login final : public ui::runtime::AsyncLifetime {
public:
  ui::Property<graphics::ImagePtr> qr;
  ui::Property<std::string> hint;
  ui::Property<bool> pending;

  ~Login() {
    cancel();
  }

  void cancel();
  ui::runtime::DetachedTask begin();

private:
  std::stop_source stop_;
};

void Login::cancel() {
  stop_.request_stop();
  pending = false;
  qr.set({});
  hint.set({});
}

ui::runtime::DetachedTask Login::begin() {
  cancel();
  stop_ = {};
  const auto token = stop_.get_token();
  pending = true;
  hint = "正在获取二维码…";
  using namespace qqmusic_api::auth;
  QrStatus response;
  try {
    auto result = co_await login(token);
    if (token.stop_requested()) co_return;
    auto image = graphics::Image::from_encoded(result.image);
    co_await ui::runtime::ui_thread();
    if (token.stop_requested()) co_return;
    if (!image || !result.success) {
      pending = false;
      hint = "二维码加载失败，请刷新";
      co_return;
    }
    qr = std::move(image);
    hint = "请使用手机 QQ 扫一扫";
    auto update = [token, set = hint.setter()](const QrStatus &status) {
      ui::dispatcher.post([token, set, text = status.message] {
        if (!token.stop_requested()) set(text);
      });
    };
    response = co_await wait_for_login(std::move(result.qrsig), std::move(update), token);
  } catch (const std::exception &) {
    response.message = "暂时无法连接，请重试";
  }
  co_await ui::runtime::ui_thread();
  if (token.stop_requested()) co_return;
  stop_.request_stop();
  pending = false;
  qr.set({});
  if (response.state == QrState::Done && response.has_credential) {
    // 交给账号存储发布最终验证结果，避免失败时一直显示“正在同步”。
    hint = store::user_profile_store->reset_cookie(response.cookie) ? "" : "登录失败，请重试";
  } else {
    hint = response.message.empty() ? "二维码已失效，请刷新" : response.message;
  }
}

} // namespace music
