//
// Created by love-yuri on 2026/12/16.
//

export module store:setting_store;

import std;
import sqlite;
import struct_reflection;
import yuri.core;

namespace store {

/** setting 表的一条键值记录。 */
struct SettingRow {
  std::string key;   // 属性名
  std::string value; // 配置值
};

export struct SettingStore;

/**
 * 每次设置时同步写入 SQLite 的配置属性。
 * @tparam T 字符串、布尔值、整数或浮点数
 */
export template <class T>
class SQLiteProperty {
public:
  /** 使用值类型的默认值。 */
  constexpr SQLiteProperty() = default;

  /**
   * 设置缺少记录时使用的默认值。
   * @param initial 默认值
   */
  constexpr explicit SQLiteProperty(T initial) : value_(std::move(initial)) {
  }

  /** 返回当前配置值。 */
  [[nodiscard]] const T &get() const noexcept {
    return value_;
  }

  /**
   * 立即保存配置，写入失败时保留本次会话的值。
   * @param value 新值
   */
  void set(T value);

  /**
   * 通过赋值保存配置。
   * @param value 新值
   */
  void operator=(T value) {
    set(std::move(value));
  }

private:
  friend struct SettingStore;

  /**
   * 按属性类型解析数据库中的值，不触发写入。
   * @param text 原始配置文本
   */
  void restore(std::string_view text);

  std::string_view key_; // 反射取得的成员名
  T value_ {};           // 当前值
};

/** 成员名即配置键，新增配置只需在这里声明属性及默认值。 */
struct SettingFields {
  SQLiteProperty<bool> dark { true };        // 沉浸主题
  SQLiteProperty<float> volume { 1.0f };     // 播放音量
  SQLiteProperty<std::string> last_song_mid; // 上次成功播放的歌曲 mid
  SQLiteProperty<bool> random { false };     // 是否随机播放
};

/** 跨账号保留的全局配置。 */
struct SettingStore : SettingFields {
  /** 启动时一次读取配置，按键匹配结构体成员。 */
  SettingStore();
};

template <class T>
void SQLiteProperty<T>::restore(const std::string_view text) {
  if constexpr (std::same_as<T, std::string>) {
    value_ = text;
  } else if constexpr (std::same_as<T, bool>) {
    if (text == "1" || text == "true") value_ = true;
    if (text == "0" || text == "false") value_ = false;
  } else {
    T parsed {};
    const auto end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, parsed);
    if (error != std::errc {} || ptr != end) return;
    if constexpr (std::floating_point<T>) {
      if (!std::isfinite(parsed)) return;
    }
    value_ = parsed;
  }
}

template <class T>
void SQLiteProperty<T>::set(T value) {
  value_ = std::move(value);
  try {
    // 直接格式化数值，避免 SQLite 将浮点数转换为文本时丢失精度。
    const auto text = std::format("{}", value_);
    sqlite::instance()->execute(
      "INSERT INTO setting (key, value) VALUES (?, ?) "
      "ON CONFLICT (key) DO UPDATE SET value = excluded.value",
      { key_, text }
    );
  } catch (const std::exception &error) {
    yuri::warn("保存配置 {} 失败: {}", key_, error.what());
  }
}

SettingStore::SettingStore() {
  std::vector<SettingRow> rows;
  try {
    rows = sqlite::instance()->query_all<SettingRow>("SELECT * FROM setting ORDER BY key");
  } catch (const std::exception &error) {
    yuri::warn("读取播放配置失败: {}", error.what());
  }

  // 读不到记录时也要绑定键名，保证新属性首次 set 就能写入。
  constexpr auto &names = yuri::reflection::get_names<SettingFields>;
  static_assert(!names.empty(), "无法反射配置成员，请检查属性的默认构造函数");
  const auto load = [&rows](auto &property, const std::string_view key) {
    property.key_ = key;
    const auto row = std::ranges::lower_bound(rows, key, {}, &SettingRow::key);
    if (row != rows.end() && row->key == key) property.restore(row->value);
  };
  std::apply(
    [&](auto &...properties) {
      std::size_t index = 0;
      // ReSharper disable once CppAssignedValueIsNeverUsed
      (load(properties, names[index++]), ...);
    },
    yuri::reflection::tie(static_cast<SettingFields &>(*this))
  );
}

SettingStore settings;                                // 全局配置实例
export SettingStore *const setting_store = &settings; // 全局配置入口

} // namespace store
