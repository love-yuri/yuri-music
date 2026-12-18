//
// Created by yuri on 2026/2/7.
//

export module pages:settings;

import std;
import yuri.core;
import yuri.ui;
import yuri.ui.dsl;
import models;
import qq_music_api;
import yuri.graphics;
import store;
import :profile_qr;
import :profile_validity;
import :settings_style;

using namespace yuri;

using namespace ui::layout;
using namespace ui;
using namespace ui::components;
using namespace ui::theme;
using namespace graphics;
using render::PaintDesc;

namespace style = pages::settings_style; // 设置界面的样式令牌

constexpr auto kPerformanceIcon = "resources/svg/activity.svg"; // 性能监测图标路径

/** 把唯一子控件限制在最大宽度内并水平居中的滚动内容层。 */
class CenteredColumn final : public Widget {
public:
  /**
   * 创建内容层。
   * @param parent 父控件
   */
  explicit CenteredColumn(Widget *parent);

  /** 把内容列摆放在水平居中、不超过最大宽度的位置。 */
  void layout_children() override;
};

export namespace pages {

/** 管理 QQ 音乐登录和开发工具入口的设置页，内容是居中的单列分组列表，超过一屏时滚动。 */
class SettingsPage final : public ScrollArea, public ui::runtime::AsyncLifetime {
public:
  /**
   * 创建设置页面。
   * @param parent 页面容器
   */
  explicit SettingsPage(Widget *parent = nullptr);

  /** 获取打开渲染性能监测窗口的按钮。 */
  [[nodiscard]] Button &performance_button() const {
    return *performance_button_;
  }

  /** 先按内容列宽度确定扫码面板的排列方式，再测量和排列滚动内容。 */
  void layout_children() override;

  /**
   * 先绘制页面背景，再由滚动区域绘制内容和滚动条。
   * @param canvas 目标画布
   */
  void render(Canvas *canvas) override;

private:
  /** 打开扫码面板并获取新的二维码。 */
  void show_qr_panel();

  /** 刷新登录有效期并提示结果。 */
  ui::runtime::DetachedTask refresh_validity() const;

  /** 返回账号设置。 */
  void show_account_panel();

  /** 声明设置页的滚动内容。 */
  dsl::BoxNode build();

  Property<bool> show_qr_;     // 当前是否显示扫码面板
  ProfileQr *qr_ = nullptr;    // 首次扫码时创建并保留
  Button *performance_button_; // 打开性能监测窗口按钮
};

} // namespace pages

/**
 * 创建分组列表：小标题下方是带圆角底色的行容器。
 * @param title 分区标题
 * @param rows 分区内的行
 * @return 分区节点
 */
dsl::BoxNode group(const std::string_view title, dsl::BoxNode rows) {
  const auto &colors = ui::theme::theme().colors;
  return dsl::VBox(Alignment::Top)
    .spacing(style::kHeaderSpacing)(
      dsl::Label(title)
        .size(style::kHeaderSize)
        .color(colors.text_muted)
        .content_align(Alignment::CenterLeft),
      dsl::Border()
        .background(colors.card)
        .border(style::kCardEdge)
        .radius(ui::theme::theme().metrics.radius_inset)(std::move(rows))
    );
}

/**
 * 格式化 QQ 音乐登录凭证的剩余时间，精确到分钟。
 * @param remaining 剩余有效秒数
 * @return 有效期文案
 */
std::string format_remaining_time(const std::int64_t remaining) {
  if (remaining < 0) return "已过期";
  if (remaining == 0) return "剩余时间未知";
  constexpr auto kSecondsPerMinute = 60;                // 每分钟秒数
  constexpr auto kMinutesPerHour = 60;                  // 每小时分钟数
  constexpr auto kMinutesPerDay = 24 * kMinutesPerHour; // 每天分钟数
  const auto minutes = remaining / kSecondsPerMinute;
  if (minutes == 0) return "即将过期";
  if (minutes < kMinutesPerHour) return std::format("剩余 {} 分钟", minutes);

  // 整点或整天时省略为零的单位
  if (minutes < kMinutesPerDay) {
    const auto rest = minutes % kMinutesPerHour;
    return rest == 0 ? std::format("剩余 {} 小时", minutes / kMinutesPerHour) :
                       std::format("剩余 {} 小时 {} 分钟", minutes / kMinutesPerHour, rest);
  }
  const auto rest = minutes % kMinutesPerDay / kMinutesPerHour;
  return rest == 0 ? std::format("剩余 {} 天", minutes / kMinutesPerDay) :
                     std::format("剩余 {} 天 {} 小时", minutes / kMinutesPerDay, rest);
}

CenteredColumn::CenteredColumn(Widget *parent) : Widget(parent) {
}

void CenteredColumn::layout_children() {
  if (children().empty()) return;

  // 列宽不超过上限，窄窗口下占满可用宽度，始终在页面内水平居中
  auto &column = *children().front();
  const auto column_width = std::min(style::kColumnWidth, std::max(0.0f, width_));
  column.set_geometry(
    (width_ - column_width) * 0.5f, 0.0f, column_width, column.desired_size().height
  );
  Widget::layout_children();
}

pages::SettingsPage::SettingsPage(Widget *parent) : ScrollArea(parent) {
  set_padding(Insets(style::kPageInset, style::kPageTop));
  auto *column = new CenteredColumn(this);
  dsl::mount_into(*column, build());
  bind(store::user_profile_store->logged_in, [this](const bool logged_in) {
    if (logged_in) show_account_panel();
  });
}

dsl::BoxNode pages::SettingsPage::build() {
  auto &profile = *store::user_profile_store;
  const auto &theme = ui::theme::theme();
  const auto &colors = theme.colors;
  auto account =
    dsl::Border().padding(style::kRowInset, style::kRowPadding)(dsl::HBox(style::kRowSpacing)(
      dsl::Avatar(style::kAvatarSize, 3.f)
        .vcenter()
        .fallback("音")
        .colors(colors.avatar_ring, colors.avatar_surface, colors.text_muted)
        .source(profile.avatar_image),
      dsl::VBox(Alignment::Center)
        .spacing(style::kLineSpacing)
        .flex(1)(
          dsl::Component<StrongLabel>("")
            .property<&StrongLabel::set_text>(profile.nick_name)
            .configure([](StrongLabel &name) {
              name.set_font_size(style::kNameSize);
              name.set_color(ui::theme::theme().colors.text_title);
            }),
          dsl::Label(profile.status_text)
            .size(style::kBodySize)
            .color(colors.text_muted)
            .content_align(Alignment::CenterLeft)
        ),
      dsl::Component<Button>("扫码登录")
        .visible(!profile.logged_in)
        .vcenter()
        .flex(0)
        .configure([](Button &button) {
          button.set_variant(ButtonVariant::Primary);
          style_accessory_button(button, ui::theme::theme(), true);
        })
        .on<&Button::clicked, &SettingsPage::show_qr_panel>(this)
    ));

  auto qr = dsl::Component<ProfileQr>().ref(qr_).configure([this](ProfileQr &panel) {
    style_accessory_button(panel.back_button(), ui::theme::theme(), false);
    panel.connect(panel.back_button().clicked, [this] {
      show_account_panel();
    });
  });

  auto validity = dsl::Component<ProfileValidity>().configure([this](ProfileValidity &row) {
    style_accessory_button(row.refresh_button(), ui::theme::theme(), false);
    row.connect(row.refresh_button().clicked, [this] {
      static_cast<void>(refresh_validity());
    });
    row.set_remaining_text(format_remaining_time(qqmusic_session->expires_in()));
    row.connect(store::user_profile_store->user_changed, [&row](const User &) {
      row.set_remaining_text(format_remaining_time(qqmusic_session->expires_in()));
    });
  });

  return dsl::VBox(Alignment::Top)
    .spacing(style::kGroupSpacing)(
      dsl::Component<StrongLabel>("设置").configure([](StrongLabel &title) {
        title.set_font_size(style::kTitleSize);
        title.set_color(theme::theme().colors.text_title);
      }),
      group(
        "账号",
        dsl::VBox(Alignment::Top)(
          dsl::Switch(show_qr_).keep_alive()(
            dsl::Case(false, std::move(account)),
            dsl::Case(true, std::move(qr))
          ),
          dsl::When(profile.logged_in).then(std::move(validity))
        )
      ),
      group(
        "开发者",
        dsl::VBox(Alignment::Top)
          .spacing(0.0f)(dsl::Border().padding(style::kRowInset, style::kRowPadding)(
            dsl::HBox().spacing(style::kRowSpacing)(
              dsl::Component<IconTile>(kPerformanceIcon, style::kTileColor).vcenter(),
              dsl::VBox(Alignment::Center)
                .spacing(style::kLineSpacing)
                .flex(1)(
                  dsl::Label("渲染性能监测")
                    .size(style::kRowTitleSize)
                    .color(colors.text_title)
                    .content_align(Alignment::CenterLeft),
                  dsl::Label("实时查看各窗口的帧率、帧耗时和 CPU、GPU 占用")
                    .size(style::kBodySize)
                    .color(colors.text_muted)
                    .content_align(Alignment::CenterLeft)
                ),
              dsl::Component<Button>("打开窗口")
                .ref(performance_button_)
                .vcenter()
                .flex(0)
                .configure([](Button &button) {
                  style_accessory_button(button, ui::theme::theme(), false);
                })
            )
          ))
      ).visible(ui::supports_multiple_windows())
    );
}

void pages::SettingsPage::layout_children() {
  // 扫码面板的高度取决于排列方式，要先于滚动区域的内容测量确定下来
  const auto column =
    std::min(style::kColumnWidth, std::max(0.0f, width() - 2.0f * style::kPageInset));
  if (qr_) qr_->set_stacked(column < style::kQrInlineWidth);
  ScrollArea::layout_children();
}

void pages::SettingsPage::render(Canvas *canvas) {
  // 滚动区域在绘制内容之后才调用 paint，页面背景只能画在内容之前
  canvas->save();
  canvas->translate(x_, y_);
  canvas->draw_rect(Rect::make_wh(width_, height_), PaintDesc { .color = kPage });
  canvas->restore();
  ScrollArea::render(canvas);
}

void pages::SettingsPage::show_qr_panel() {
  show_qr_ = true;
  qr_->start_login();
}

runtime::DetachedTask pages::SettingsPage::refresh_validity() const {
  const auto cookie = qqmusic_session->credentials().cookie;
  qqmusic_api::auth::RefreshResult result;
  try {
    result = co_await qqmusic_api::auth::refresh();
  } catch (const std::exception &error) {
    warn("刷新 QQ 音乐登录有效期失败: {}", error.what());
  }
  co_await runtime::ui_thread();
  if (cookie != qqmusic_session->credentials().cookie) co_return;
  const auto &notifications = NotificationService::service();
  if (result.success && store::user_profile_store->reset_cookie(result.cookie)) {
    notifications.notify("登录有效期已刷新", NotificationType::Success);
  } else {
    notifications.notify("刷新登录有效期失败，请稍后重试", NotificationType::Error);
  }
}

void pages::SettingsPage::show_account_panel() {
  if (qr_) qr_->cancel_login();
  show_qr_ = false;
}
