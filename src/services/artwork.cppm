export module music.artwork;

import std;
import yuri.ui;
import yuri.graphics;
import yuri.core;
import qq_music_api;

using namespace yuri;
using namespace yuri::graphics;

export namespace music {

/** 共用的封面请求，一个 MID 同一尺寸只解码一次。释放最后一行后，低频项可被逐出。 */
class ArtworkCache final : public ui::runtime::AsyncLifetime {
public:
  using ImageState = ui::Property<ImagePtr>;
  [[nodiscard]] std::shared_ptr<ImageState> get(std::string mid, bool large);
  /** 在没有封面的离线场景中使用与详情页一致的默认封套。 */
  static void fallback(Canvas *canvas, const Rect &rect);

private:
  struct Entry {
    std::shared_ptr<ImageState> image;
    std::size_t stamp;
  };

  ui::runtime::DetachedTask fetch(std::string mid, int size, std::weak_ptr<ImageState> target);
  std::unordered_map<std::string, Entry> entries_;
  std::size_t stamp_ = 0;
};

/** 共享缓存由窗口生命周期管理。 */
ArtworkCache &artwork_cache() {
  return *injector->get_required_service<ArtworkCache>();
}

} // namespace music

namespace music {

std::shared_ptr<ArtworkCache::ImageState> ArtworkCache::get(std::string mid, const bool large) {
  const auto key = (large ? "L" : "S") + mid;
  if (const auto it = entries_.find(key); it != entries_.end()) {
    it->second.stamp = ++stamp_;
    return it->second.image;
  }
  // 小图、原图分开限额，避免跳过大量歌曲时长驻大图。
  const std::size_t limit = large ? 2 : 28;
  std::size_t count = 0;
  auto oldest = entries_.end();
  auto inactive = entries_.end();
  for (auto it = entries_.begin(); it != entries_.end(); ++it) {
    if (it->first[0] != key[0]) continue;
    ++count;
    if (oldest == entries_.end() || it->second.stamp < oldest->second.stamp) oldest = it;
    if (
      it->second.image.use_count() == 1
      && (inactive == entries_.end() || it->second.stamp < inactive->second.stamp)
    )
      inactive = it;
  }
  // 超高窗口中可见行可能超过上限。已挂载的行自己持有 ImageState，移出缓存不影响显示。
  if (count >= limit) entries_.erase(inactive == entries_.end() ? oldest : inactive);
  auto image = std::make_shared<ImageState>();
  entries_.emplace(key, Entry { image, ++stamp_ });
  if (!mid.empty()) fetch(std::move(mid), large ? 800 : 150, image);
  return image;
}

ui::runtime::DetachedTask
ArtworkCache::fetch(std::string mid, const int size, std::weak_ptr<ImageState> target) {
  ImagePtr value;
  try {
    const auto bytes = co_await qqmusic_api::album::get_album_cover(size, mid);
    if (target.expired()) co_return;
    if (!bytes.empty()) value = Image::from_encoded(bytes);
  } catch (const std::exception &) {
    // 资源暂时不可用时保持封套占位，列表仍可交互。
  }
  co_await ui::runtime::ui_thread();
  if (auto state = target.lock()) {
    if (value)
      *state = std::move(value);
    else {
      const auto it = entries_.find((size == 800 ? "L" : "S") + mid);
      if (it != entries_.end() && it->second.image == state) entries_.erase(it);
    }
  }
}

void ArtworkCache::fallback(Canvas *canvas, const Rect &rect) {
  const auto w = rect.width();
  const auto y = rect.center_y();
  canvas->draw_rect(rect, ui::render::PaintDesc { .color = 0xff925473 });
  canvas->draw_circle(rect.center_x(), y, w * .23f, ui::render::PaintDesc { .color = 0xffffc69d });
  canvas->draw_rect(
    Rect::make_xywh(rect.left, y, w, w * .5f), ui::render::PaintDesc { .color = 0xff302c50 }
  );
  for (int i = 0; i < 10; ++i) {
    const auto x = rect.center_x() + w * .027f * std::sin(i * 2.7f);
    const auto dx = w * (.21f - i * .019f);
    const auto line = y + w * (i + .5f) * .047f;
    canvas->draw_line(
      x - dx,
      line,
      x + dx,
      line,
      ui::render::PaintDesc {
        .color = with_alpha(0xffffbe98, 210 - i * 19), .stroke_width = w * .018f }
    );
  }
}

} // namespace music
