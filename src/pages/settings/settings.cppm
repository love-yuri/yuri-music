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
class SettingsPage final : public ScrollArea {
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
  void show_qr_panel() const;

  /** 刷新登录有效期并提示结果。 */
  void refresh_validity() const;

  /** 返回账号设置。 */
  void show_account_panel() const;

  /** 按当前登录凭证更新有效期文案。 */
  void update_validity() const;

  CenteredColumn *content_;    // 页面的可滚动内容
  Widget *account_;            // 账号资料行
  ProfileQr *qr_;              // 扫码面板
  ProfileValidity *validity_;  // 登录有效期行
  StrongLabel *name_;          // 账号昵称
  Button *login_button_;       // 扫码登录按钮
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
    .spacing(style::kHeaderSpacing)
    .children(
      dsl::Label(title)
        .size(style::kHeaderSize)
        .color(colors.text_muted)
        .content_align(Alignment::CenterLeft),
      dsl::Border()
        .background(colors.card)
        .border(style::kCardEdge)
        .radius(ui::theme::theme().metrics.radius_inset)
        .children(std::move(rows))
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

pages::SettingsPage::SettingsPage(Widget *parent) :
  ScrollArea(parent), content_(new CenteredColumn(this)) {
  auto &profile = *store::user_profile_store;
  const auto &theme = ui::theme::theme();
  const auto &colors = theme.colors;
  namespace dsl = ui::dsl;
  set_padding(Insets(style::kPageInset, style::kPageTop));

  // 内容列：页面标题在前，各分组从上到下排列
  dsl::mount_into(
    *content_,
    dsl::VBox(Alignment::Top)
      .spacing(style::kGroupSpacing)
      .children(
        dsl::custom([&colors](Widget &parent) {
          auto *const title = new StrongLabel("设置", &parent);
          title->set_font_size(style::kTitleSize);
          title->set_color(colors.text_title);
          return title;
        }),
        group(
          "账号",
          dsl::VBox(Alignment::Top)
            .spacing(0.0f)
            .children(
              // 账号资料行：头像、昵称和状态，扫码登录固定在行尾
              dsl::Border()
                .padding(style::kRowInset, style::kRowPadding)
                .children(
                  dsl::HBox()
                    .spacing(style::kRowSpacing)
                    .ref(account_)
                    .children(
                      dsl::Avatar(style::kAvatarSize, 3.0f)
                        .vcenter()
                        .fallback("音")
                        .colors(colors.avatar_ring, colors.avatar_surface, colors.text_muted)
                        .image(profile.avatar_image),
                      dsl::VBox(Alignment::Center)
                        .spacing(style::kLineSpacing)
                        .flex(1)
                        .children(
                          dsl::custom([&colors](Widget &parent) {
                            auto *const name = new StrongLabel("未登录", &parent);
                            name->set_font_size(style::kNameSize);
                            name->set_color(colors.text_title);
                            return name;
                          }).ref(name_),
                          dsl::Label("")
                            .text(profile.status_text)
                            .size(style::kBodySize)
                            .color(colors.text_muted)
                            .content_align(Alignment::CenterLeft)
                        ),
                      dsl::PrimaryButton("扫码登录")
                        .ref(login_button_)
                        .vcenter()
                        .flex(0)
                        .on_click<&SettingsPage::show_qr_panel>(this)
                    )
                ),
              // 扫码面板与账号资料行共用同一张列表
              Profile_qr().ref(qr_).hidden(),
              profile_validity().ref(validity_)
            )
        ),
        group(
          "开发者",
          dsl::VBox(Alignment::Top)
            .spacing(0.0f)
            .children(
              dsl::Border()
                .padding(style::kRowInset, style::kRowPadding)
                .children(
                  dsl::HBox()
                    .spacing(style::kRowSpacing)
                    .children(
                      dsl::custom([](Widget &p) {
                        return new IconTile(kPerformanceIcon, style::kTileColor, &p);
                      }).vcenter(),
                      dsl::VBox(Alignment::Center)
                        .spacing(style::kLineSpacing)
                        .flex(1)
                        .children(
                          dsl::Label("渲染性能监测")
                            .size(style::kRowTitleSize)
                            .color(colors.text_title)
                            .content_align(Alignment::CenterLeft),
                          dsl::Label("实时查看各窗口的帧率、帧耗时和 CPU、GPU 占用")
                            .size(style::kBodySize)
                            .color(colors.text_muted)
                            .content_align(Alignment::CenterLeft)
                        ),
                      dsl::Button("打开窗口").ref(performance_button_).vcenter().flex(0)
                    )
                )
            )
        )
      )
  );

  // 行尾按钮统一为紧凑尺寸，只有扫码登录使用主操作样式
  style_accessory_button(*login_button_, theme, true);
  style_accessory_button(validity_->refresh_button(), theme, false);
  style_accessory_button(*performance_button_, theme, false);
  style_accessory_button(qr_->back_button(), theme, false);

  connect<&SettingsPage::show_account_panel>(qr_->back_button().clicked);
  connect<&SettingsPage::refresh_validity>(validity_->refresh_button().clicked);
  bind(profile.nick_name, [this](const std::string &nick_name) {
    name_->set_text(nick_name);
  });

  bind(profile.logged_in, [this](const bool logged_in) {
    login_button_->set_visible(!logged_in);
    validity_->set_visible(logged_in);
    if (logged_in) {
      update_validity();
      show_account_panel();
    }
  });

  connect(profile.user_changed, [this](const User &) {
    update_validity();
  });
}

void pages::SettingsPage::layout_children() {
  // 扫码面板的高度取决于排列方式，要先于滚动区域的内容测量确定下来
  const auto column =
    std::min(style::kColumnWidth, std::max(0.0f, width() - 2.0f * style::kPageInset));
  qr_->set_stacked(column < style::kQrInlineWidth);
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

void pages::SettingsPage::show_qr_panel() const {
  account_->set_visible(false);
  qr_->set_visible(true);
  qr_->start_login();
}

void pages::SettingsPage::refresh_validity() const {
  thread_manager->addTask([] {
    try {
      const auto res = qqmusic_api::auth::refresh();
      const bool refreshed = store::user_profile_store->reset_cookie(res.cookie);
      const auto &notifications = NotificationService::service();
      if (refreshed) {
        notifications.notify("登录有效期已刷新", NotificationType::Success);
      } else {
        notifications.notify("刷新登录有效期失败，请重新扫码登录", NotificationType::Error);
      }
    } catch (const std::exception &error) {
      yuri::warn("刷新 QQ 音乐登录有效期失败: {}", error.what());
      NotificationService::service().notify(
        "刷新登录有效期失败，请稍后重试", NotificationType::Error
      );
    }
  });
}

void pages::SettingsPage::show_account_panel() const {
  qr_->set_visible(false);
  account_->set_visible(true);
}

void pages::SettingsPage::update_validity() const {
  validity_->set_remaining_text(format_remaining_time(qqmusic_session->expires_in()));
}
