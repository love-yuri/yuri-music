export module music.stage;

import std;
import yuri.core;
import yuri.ui;
import yuri.graphics;
import music.library;
import pages;

using namespace yuri;

export namespace music {

/** 窗口缩放时一次算出封套、文字和控件共用的尺寸约束。播放帧不更新此属性。 */
struct StageFrame {
  bool compact = false;
  double inset = 0;
  double gutter = 0;
  double span = 0;
  double stage = 0;
  double controls = 0;
  double keys = 0;
  double pitch = 0;
  double key = 0;
  double title = 0;
  double caption = 0;
  double info = 0;
  double lyrics_left = 0;
  double lyrics_width = 0;
  double cover_left = 0;
  double cover_top = 0;
  double side = 0;
  bool operator==(const StageFrame &) const = default;
};

class StageModel {
public:
  ui::Property<StageFrame> frame;
  pages::AlbumPalette palette;

  void resize(double width, double height) {
    StageFrame next;
    const auto w = std::min(width, 1580.);
    const auto h = std::max(0., height - 40.);
    const auto margin = (width - w) * .5;
    next.compact = w < 680. || h < 320.;
    next.inset = w * .055;
    next.gutter = margin + next.inset;
    next.span = w - next.inset * 2.;
    next.controls = std::clamp(h * .217, 102., 160.);
    next.stage = std::max(0., h - next.controls - std::clamp(h * .04, 10., 40.));
    next.keys = next.compact ? std::min(next.span, 356.) : std::min(next.span * .51, 384.);
    next.pitch = std::max(0., (next.keys - 40.) * .25);
    next.key = std::min({ 62., next.keys * .198, next.controls * .5 });
    next.title = next.compact ? 19. : std::clamp(std::round(w * .026), 21., 32.);
    next.caption = std::round(next.title * .68);
    next.info = std::min(next.controls * .57, next.title * 2.42);
    if (next.compact) {
      next.side = std::min({ w * .23, h * .17, 126. });
      next.cover_left = next.gutter;
      next.cover_top = 44.;
      next.lyrics_left = margin + std::max(0., next.inset - 14.);
      next.lyrics_width = width - next.lyrics_left * 2.;
    } else {
      next.side = std::min(w * .346, next.stage * .68);
      next.cover_left = margin + w * .249 - next.side * .5;
      next.cover_top = 40. + next.stage * .495 - next.side * .5;
      next.lyrics_left = margin + w * .46;
      next.lyrics_width = w * .52;
    }
    frame = next;
  }
};

StageModel &stage_model() {
  return *injector->get_required_service<StageModel>();
}

const ui::Property<StageFrame> &frame() {
  return stage_model().frame;
}

} // namespace music

namespace music {

/** 保留原播放器的中西文字体选择和文本基线，字重、尺寸与内容由 Vue 绑定。 */
class AlbumLine final : public ui::Widget {
public:
  explicit AlbumLine(Widget *parent) : Widget(parent) {
    line_.set_alignment(ui::layout::Alignment::CenterLeft);
  }

  void set_text(const std::string &value) {
    line_.set_text(value);
    mark_layout_dirty();
  }

  void set_heading(bool value) {
    heading_ = value;
    line_.set_color(value ? 0xffffffff : 0xbfffffff);
    mark_layout_dirty();
  }

  void set_size(double size) {
    font_size_ = static_cast<float>(size);
    mark_layout_dirty();
  }

  void layout_children() override {
    line_.set_font(pages::detail_font(font_size_, heading_, line_.text()));
    line_.update(local_bounds());
  }

  void paint(graphics::Canvas *canvas) override {
    line_.draw(canvas);
  }

private:
  ui::render::RenderText line_;
  float font_size_ = 19.f;
  bool heading_ = false;
};

ui::dsl::Create action(pages::DetailAction kind, std::function<void()> handler) {
  return [kind, handler = std::move(handler)](ui::Widget &parent) {
    auto *button = new pages::DetailButton(&parent, kind);
    button->connect(button->clicked, handler);
    if (kind == pages::DetailAction::Lyrics) {
      button->bind(library().lyrics, [button](bool active) {
        button->set_selected(active);
      });
    } else if (kind == pages::DetailAction::Mode) {
      button->bind(library().random_order, [button](bool random) {
        button->set_selected(random);
      });
    }
    return button;
  };
}

} // namespace music

export namespace music {

ui::dsl::Create AlbumText(
  ui::Expression<std::string> text,
  ui::Expression<double> size,
  ui::Expression<bool> heading
) {
  return ui::dsl::Component<AlbumLine>()
    .property<&AlbumLine::set_text>(text)
    .property<&AlbumLine::set_heading>(heading)
    .property<&AlbumLine::set_size>(size)
    .take();
}

ui::dsl::Create AlbumBackdrop() {
  return [](ui::Widget &parent) {
    auto &model = stage_model();
    auto *scene = new pages::AlbumScene(&parent, model.palette);
    scene->bind(model.frame, [scene](const StageFrame &f) {
      scene->position(
        graphics::Rect::make_xywh(
          static_cast<float>(f.cover_left),
          static_cast<float>(f.cover_top),
          static_cast<float>(f.side),
          static_cast<float>(f.side)
        ),
        f.compact
      );
    });
    scene->bind(library().detail, [scene](bool active) {
      scene->activate(active);
    });
    scene->bind(library().artwork, [scene](const graphics::ImagePtr &image) {
      scene->set_cover(image);
    });
    return scene;
  };
}

ui::dsl::Create Karaoke(ui::Expression<std::string> mid, ui::Expression<bool> active) {
  auto selection = ui::combine(active, mid, [](bool visible, const auto &song) {
    return visible ? std::optional<std::string>(song) : std::nullopt;
  });
  return ui::dsl::Component<pages::SongLyrics>()
    .configure([selection](pages::SongLyrics &view) {
      view.bind(selection, [&view](const auto &song) {
        if (song) view.show_song(*song);
      });
    })
    .take();
}

ui::dsl::Create SpectrumSeek() {
  return [](ui::Widget &parent) {
    return new pages::DetailSlider(&parent, stage_model().palette);
  };
}

ui::dsl::Create DetailOrder(std::function<void()> onClick) {
  return action(pages::DetailAction::Mode, std::move(onClick));
}

ui::dsl::Create DetailPrevious(std::function<void()> onClick) {
  return action(pages::DetailAction::Previous, std::move(onClick));
}

ui::dsl::Create DetailToggle(std::function<void()> onClick) {
  return action(pages::DetailAction::Play, std::move(onClick));
}

ui::dsl::Create DetailNext(std::function<void()> onClick) {
  return action(pages::DetailAction::Next, std::move(onClick));
}

ui::dsl::Create DetailLyrics(std::function<void()> onClick) {
  return action(pages::DetailAction::Lyrics, std::move(onClick));
}

} // namespace music
