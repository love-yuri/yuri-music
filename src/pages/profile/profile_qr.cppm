export module pages:profile_qr;

import std;
import yuri.ui;
import yuri.ui.dsl;
import yuri.core;
import qq_music_api;
import store;
import :settings_style;

using namespace ui::layout;
using ui::Widget;
using namespace ui::components;

export namespace pages {

/** 提供二维码、标题、状态提示和返回按钮的扫码面板，宽时左右排列，窄时上下堆叠。 */
class ProfileQr final : public Widget {
public:
  /**
   * 创建扫码面板。
   * @param parent 父控件
   */
  explicit ProfileQr(Widget *parent);

  /** 等待二维码请求并停止扫码轮询。 */
  ~ProfileQr() override;

  /** 获取返回账号设置的按钮。 */
  [[nodiscard]] Button &back_button() const;

  /** 获取新的登录二维码。 */
  void start_login();

  /**
   * 切换排列方式，并排时文字会被挤得过窄就改为上下堆叠。
   * @param stacked 是否上下堆叠
   */
  void set_stacked(bool stacked);

  /** 按排列方式摆放二维码、文字和返回按钮。 */
  void layout_children() override;

private:
  /** 构建扫码面板。 */
  void setup_ui();

  /** 计算二维码与文字并排时的高度。 */
  [[nodiscard]] float inline_height() const noexcept;

  /** 计算二维码和文字上下堆叠时的高度。 */
  [[nodiscard]] float stacked_height() const;

  Button *back_;                 // 返回账号设置
  Border *qr_panel_;             // 二维码白色底板
  Widget *qr_stack_widget_;      // 二维码切换容器
  Image *qr_code_;               // 二维码图片
  StrongLabel *title_;           // 标题
  Label *tip_label_;             // 状态提示
  bool stacked_ = false;         // 是否上下堆叠
  std::future<void> login_task_; // 获取二维码的后台任务
};

} // namespace pages

pages::ProfileQr::ProfileQr(Widget *parent) :
  Widget(parent), back_(new Button("返回", this)), qr_panel_(new Border(this)),
  title_(new StrongLabel("QQ 音乐扫码登录", this)),
  tip_label_(new Label("请使用手机 QQ 扫一扫", this)) {
  setup_ui();
}

pages::ProfileQr::~ProfileQr() {
  if (login_task_.valid()) {
    login_task_.wait();
    qqmusic_api::auth::cancel();
  }
}

void pages::ProfileQr::setup_ui() {
  namespace dsl = ui::dsl;
  const auto &colors = ui::theme::theme().colors;

  // 二维码底板四周留白，保证二维码有足够的静区
  qr_panel_->set_background(colors.surface_solid);
  qr_panel_->set_radius(ui::theme::theme().metrics.radius);
  qr_panel_->set_padding(settings_style::kQrQuietZone);
  qr_panel_->set_fixed_size(settings_style::kQrPanelSize, settings_style::kQrPanelSize);
  dsl::mount_into(
    *qr_panel_,
    dsl::Stack()
      .ref(qr_stack_widget_)
      .children(
        dsl::Label("二维码")
          .size(settings_style::kBodySize)
          .color(colors.text_muted)
          .content_align(Alignment::Center)
          .align(Alignment::Center),
        dsl::Image().ref(qr_code_)
      )
  );

  title_->set_font_size(settings_style::kNameSize);
  title_->set_color(colors.text_title);

  tip_label_->set_font_size(settings_style::kBodySize);
  tip_label_->set_color(colors.text_muted);
  tip_label_->set_context_alignment(Alignment::CenterLeft);

  set_preferred_height(inline_height());
}

void pages::ProfileQr::start_login() {
  if (
    login_task_.valid()
    && login_task_.wait_for(std::chrono::seconds::zero()) != std::future_status::ready
  ) {
    return;
  }

  tip_label_->set_text("请使用手机 QQ 扫一扫");
  auto *const stack = qr_stack_widget_->layout<StackLayout>();
  void(stack->show(*qr_stack_widget_->children().front()));
  login_task_ = thread_manager->addTask([this, stack] {
    using namespace qqmusic_api;
    const auto result = auth::login([this](const auth::QrStatus &status) {
      tip_label_->set_text(status.message);
      if (status.state == auth::QrState::Done) {
        if (store::user_profile_store->reset_cookie(status.cookie)) {
          NotificationService::service().notify("已登录 QQ 音乐", NotificationType::Success);
          back_->clicked.emit();
        } else {
          tip_label_->set_text("保存登录状态失败，请返回重试");
        }
      }
    });
    if (!result.success) {
      tip_label_->set_text(result.message);
      return;
    }
    qr_code_->load_from_data(result.image.data(), result.image.size());
    void(stack->show(*qr_code_));
  });
}

void pages::ProfileQr::set_stacked(const bool stacked) {
  if (stacked_ == stacked) return;
  stacked_ = stacked;

  // 堆叠时文字居中，并排时文字靠左
  const auto alignment = stacked ? Alignment::TopCenter : Alignment::CenterLeft;
  title_->set_context_alignment(alignment);
  tip_label_->set_context_alignment(alignment);
  set_preferred_height(stacked ? stacked_height() : inline_height());
}

void pages::ProfileQr::layout_children() {
  namespace style = settings_style;
  const auto inset = style::kRowInset;
  const auto top = style::kRowPadding;
  const auto inner_width = std::max(0.0f, width_ - 2.0f * inset);
  const auto inner_height = std::max(0.0f, height_ - 2.0f * top);
  const auto title_height = title_->desired_size().height();
  const auto tip_height = tip_label_->desired_size().height();
  const auto back_size = back_->desired_size();

  if (stacked_) {
    // 二维码居中，标题、提示和返回按钮依次排在下方
    const auto panel_x = inset + std::max(0.0f, inner_width - style::kQrPanelSize) * 0.5f;
    qr_panel_->set_geometry(panel_x, top, style::kQrPanelSize, style::kQrPanelSize);
    const auto title_y = top + style::kQrPanelSize + style::kQrSpacing;
    title_->set_geometry(inset, title_y, inner_width, title_height);
    const auto tip_y = title_y + title_height + style::kLineSpacing;
    tip_label_->set_geometry(inset, tip_y, inner_width, tip_height);
    const auto back_x = inset + std::max(0.0f, inner_width - back_size.width()) * 0.5f;
    back_->set_geometry(
      back_x, tip_y + tip_height + style::kQrSpacing, back_size.width(), back_size.height()
    );
  } else {
    // 二维码靠左顶替头像的位置，文字占中间，返回按钮固定在行尾
    const auto text_width = std::max(
      0.0f, inner_width - style::kQrPanelSize - 2.0f * style::kQrSpacing - back_size.width()
    );
    const auto text_x = inset + style::kQrPanelSize + style::kQrSpacing;
    const auto text_height = title_height + style::kLineSpacing + tip_height;
    const auto text_y = top + std::max(0.0f, inner_height - text_height) * 0.5f;
    qr_panel_->set_geometry(inset, top, style::kQrPanelSize, style::kQrPanelSize);
    title_->set_geometry(text_x, text_y, text_width, title_height);
    tip_label_->set_geometry(
      text_x, text_y + title_height + style::kLineSpacing, text_width, tip_height
    );
    const auto back_y = top + std::max(0.0f, inner_height - back_size.height()) * 0.5f;
    back_->set_geometry(
      inset + inner_width - back_size.width(), back_y, back_size.width(), back_size.height()
    );
  }

  Widget::layout_children();
}

float pages::ProfileQr::inline_height() const noexcept {
  return settings_style::kQrPanelSize + 2.0f * settings_style::kRowPadding;
}

float pages::ProfileQr::stacked_height() const {
  return settings_style::kQrPanelSize + settings_style::kQrSpacing + title_->desired_size().height()
         + settings_style::kLineSpacing + tip_label_->desired_size().height()
         + settings_style::kQrSpacing + back_->desired_size().height()
         + 2.0f * settings_style::kRowPadding;
}

Button &pages::ProfileQr::back_button() const {
  return *back_;
}

/**
 * 创建扫码面板的自定义节点。
 * @return 自定义节点
 */
export ui::dsl::Custom Profile_qr() {
  return ui::dsl::custom([](Widget &parent) {
    return new pages::ProfileQr(&parent);
  });
}
