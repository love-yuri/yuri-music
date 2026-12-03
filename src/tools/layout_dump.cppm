module;
#if defined(__GNUG__)
#include <cxxabi.h>
#endif

export module layout_dump;

import std;
import yuri.ui.widgets;

using namespace ui::widgets;

namespace {

/**
 * 获取控件的可读类型名，无法反修饰时退回原始名称。
 * @param widget 目标控件
 * @return 可读类型名
 */
std::string widget_type_name(const Widget &widget) {
  const char *raw = typeid(widget).name();
  std::string name = raw;
#if defined(__GNUG__)
  int status = 0;
  const std::unique_ptr<char, decltype(&std::free)> demangled(
    abi::__cxa_demangle(raw, nullptr, nullptr, &status), &std::free
  );
  if (status == 0 && demangled) {
    name = demangled.get();
  }
#endif
  // 模块限定名形如 Type@module，截去模块部分便于阅读
  if (const auto at = name.find('@'); at != std::string::npos) {
    name.erase(at);
  }
  return name;
}

/**
 * 将控件边界格式化为固定两位小数的矩形文本。
 * @param widget 目标控件
 * @return [x, y, w, h] 形式的边界文本
 */
std::string format_bounds(const Widget &widget) {
  return std::format(
    "[{:.2f}, {:.2f}, {:.2f}, {:.2f}]", widget.x(), widget.y(), widget.width(), widget.height()
  );
}

/**
 * 深度优先递归输出控件树，子控件坐标相对父控件。
 * @param widget 当前控件
 * @param out 输出文本
 * @param depth 当前缩进层级
 */
void dump_widget(const Widget &widget, std::string &out, const std::size_t depth) {
  out.append(depth * 2, ' ');
  out += std::format(
    "{} {} {}\n",
    widget_type_name(widget),
    format_bounds(widget),
    widget.visible() ? "visible" : "hidden"
  );
  for (const auto *const child : widget.children()) {
    dump_widget(*child, out, depth + 1);
  }
}

} // namespace

/**
 * 导出控件树的布局快照文本，用于回归对比。
 * 每行记录类型名、相对父控件的边界和可见性。
 * @param root 根控件
 * @return 布局快照文本
 */
export std::string dump_tree(const Widget &root) {
  std::string out;
  dump_widget(root, out, 0);
  return out;
}
