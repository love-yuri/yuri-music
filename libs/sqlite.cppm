//
// Created by love-yuri on 2026/11/25.
//
module;
#include "sqlite3/sqlite3.h"

export module sqlite;

import std;
import struct_reflection;
import yuri.core;

namespace sqlite {

export using Value =
  std::variant<std::nullptr_t, std::int64_t, double, std::string_view>; // SQL 参数

export template <class T>
class Query;

/** 项目数据库连接。SQL 操作可从多个线程调用，SQLite 错误通过异常报告。 */
export class Database {
public:
  /**
   * 打开或创建项目数据库，版本低于目标时执行 SQL 脚本。
   * @param file 数据库文件路径
   * @param init_script 创建或升级表并设置 PRAGMA user_version 的 SQL 文本
   * @param schema_version 目标数据库版本
   */
  explicit Database(
    const std::filesystem::path &file,
    std::string_view init_script,
    std::int64_t schema_version = 1
  );

  /**
   * 执行一条无结果的 SQL 语句。
   * @param sql SQL 语句
   * @param values 按占位符顺序绑定的参数
   */
  void execute(std::string_view sql, std::initializer_list<Value> values = {}) const;

  /**
   * 执行可包含多条 SQL 语句的脚本。
   * @param sql SQL 脚本文本
   */
  void execute_script(std::string_view sql) const;

  /**
   * 查询第一行第一列的文本值。
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 文本值，无结果或 SQL NULL 时为空
   */
  [[nodiscard]] std::optional<std::string>
  query_text(std::string_view sql, std::initializer_list<Value> values = {}) const;

  /**
   * 查询第一行第一列的整数值。
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 整数值，无结果或 SQL NULL 时为空
   */
  [[nodiscard]] std::optional<std::int64_t>
  query_integer(std::string_view sql, std::initializer_list<Value> values = {}) const;

  /**
   * 按结果列名填充聚合结构体，列名可用 SQL AS 指定。
   * 支持整数、double、std::string、std::vector<std::byte> 及其 std::optional。
   * 缺失或重复的匹配列、类型不匹配或不可空成员收到 SQL NULL 时抛出异常。
   * @tparam T 包含至少一个可映射成员的聚合结构体
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 第一行，无结果时为 std::nullopt
   */
  template <class T>
  [[nodiscard]] std::optional<T>
  query_one(std::string_view sql, std::initializer_list<Value> values = {}) const;

  /**
   * 按 query_one 的列映射规则读取所有结果行。
   * @tparam T 包含至少一个可映射成员的聚合结构体
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 按查询顺序排列的结构体列表
   */
  template <class T>
  [[nodiscard]] std::vector<T>
  query_all(std::string_view sql, std::initializer_list<Value> values = {}) const;

  /**
   * 创建查询构造器。数据库连接须在构造器使用期间保持有效。
   * @tparam T 声明了 kTableName 的聚合结构体，成员名对应列名
   * @return 可以添加查询条件的构造器
   */
  template <class T>
  [[nodiscard]] Query<T> query() const;

private:
  template <class T>
  friend class Query;

  /**
   * 绑定参数并读取第一行。
   * @tparam T 结果结构体
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 第一行，无结果时为 std::nullopt
   */
  template <class T>
  [[nodiscard]] std::optional<T>
  read_one(std::string_view sql, std::span<const Value> values) const;

  /**
   * 绑定参数并读取所有行。
   * @tparam T 结果结构体
   * @param sql 查询语句
   * @param values 按占位符顺序绑定的参数
   * @return 查询结果列表
   */
  template <class T>
  [[nodiscard]] std::vector<T> read_all(std::string_view sql, std::span<const Value> values) const;

  std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)> connection_; // SQLite 连接
  mutable std::mutex mutex_;                                         // 串行化连接操作
};

/** 按模型成员构建 SELECT 查询，多个条件使用 AND 连接。 */
template <class T>
class Query {
public:
  /**
   * 添加等于条件，nullptr 对应 IS NULL。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &eq(Member T::*member, Value value);

  /**
   * 添加不等于条件，nullptr 对应 IS NOT NULL。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &neq(Member T::*member, Value value);

  /**
   * 添加大于条件。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &gt(Member T::*member, Value value);

  /**
   * 添加大于等于条件。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &gte(Member T::*member, Value value);

  /**
   * 添加小于条件。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &lt(Member T::*member, Value value);

  /**
   * 添加小于等于条件。
   * @param member 查询字段的成员指针
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &lte(Member T::*member, Value value);

  /**
   * 执行查询并读取所有匹配行。
   * @return 查询结果列表
   */
  [[nodiscard]] std::vector<T> select() const;

  /**
   * 执行查询并读取第一条匹配行。
   * @return 第一行，无匹配时为 std::nullopt
   */
  [[nodiscard]] std::optional<T> select_one() const;

private:
  friend class Database;

  using StoredValue = std::variant<std::nullptr_t, std::int64_t, double, std::string>;

  struct Condition {
    std::string_view column;     // 列名
    std::string_view comparison; // SQL 比较运算符
    StoredValue value;           // 查询参数副本
  };

  /**
   * 创建查询构造器。
   * @param database 用于执行查询的连接
   */
  explicit Query(const Database &database);

  /**
   * 解析成员名并保存查询条件。
   * @param member 查询字段的成员指针
   * @param comparison SQL 比较运算符
   * @param value 比较值
   * @return 当前查询
   */
  template <class Member>
  Query &add_condition(Member T::*member, std::string_view comparison, Value value);

  /**
   * 生成 SELECT 语句和按占位符顺序排列的参数视图。
   * @return 查询语句及其参数，字符串参数引用当前构造器
   */
  [[nodiscard]] std::pair<std::string, std::vector<Value>> build_select() const;

  const Database *database_;          // 用于执行查询的连接
  std::vector<Condition> conditions_; // 按添加顺序保存的条件
};

/**
 * 将表名或列名转义为 SQLite 标识符。
 * @param name 原始名称
 * @return 双引号包围的标识符
 */
std::string quote_identifier(const std::string_view name) {
  std::string quoted = "\"";
  for (const auto character : name) {
    quoted += character;
    if (character == '"') {
      quoted += '"';
    }
  }
  quoted += '"';
  return quoted;
}

/**
 * 将成员指针解析为对应的 SQLite 列名。
 * @tparam T 结果结构体
 * @tparam Member 成员类型
 * @param member 查询字段的成员指针
 * @return 与结构体成员同名的列名
 */
template <class T, class Member>
std::string_view column_name(Member T::*const member) {
  if (member == nullptr) {
    throw std::invalid_argument("SQLite 查询字段不能为空");
  }
  constexpr auto &names = yuri::reflection::get_names<T>;
  T row {};
  // 成员引用与名称的顺序一致，通过同一对象中的成员地址确定列下标。
  const auto addresses = std::apply(
    [](auto &...fields) {
      return std::array<const void *, sizeof...(fields)> { std::addressof(fields)... };
    },
    yuri::reflection::tie(row)
  );
  const auto match = std::ranges::find(addresses, std::addressof(row.*member));
  if (match == addresses.end()) {
    throw std::invalid_argument("SQLite 查询字段没有对应的列");
  }
  return names[match - addresses.begin()];
}

/**
 * 检查 SQLite 操作结果。
 * @param result SQLite 返回码
 * @param connection SQLite 连接
 */
void check_result(const int result, sqlite3 *const connection) {
  if (result != SQLITE_OK) {
    const auto *const message = connection ? sqlite3_errmsg(connection) : sqlite3_errstr(result);
    throw std::runtime_error("SQLite (" + std::to_string(result) + "): " + message);
  }
}

/**
 * 打开 SQLite 连接并设置锁等待时间。
 * @param file 数据库文件路径
 * @return 管理 SQLite 连接的指针
 */
auto open_connection(const std::filesystem::path &file) {
  const auto name = file.u8string();
  sqlite3 *handle = nullptr;
  constexpr int kOpenFlags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
  const int result =
    sqlite3_open_v2(reinterpret_cast<const char *>(name.c_str()), &handle, kOpenFlags, nullptr);
  std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)> connection(handle, sqlite3_close_v2);
  check_result(result, handle);
  check_result(sqlite3_busy_timeout(handle, 5000), handle);
  return connection;
}

/**
 * 将一个参数绑定到语句。
 * @param statement SQLite 语句
 * @param index 参数序号，从 1 开始
 * @param value 参数值
 * @return SQLite 返回码
 */
int bind_value(sqlite3_stmt *const statement, const int index, const Value &value) {
  if (const auto *const text = std::get_if<std::string_view>(&value)) {
    const auto *const data = text->empty() ? "" : text->data();
    return sqlite3_bind_text64(statement, index, data, text->size(), SQLITE_TRANSIENT, SQLITE_UTF8);
  }
  if (const auto *const integer = std::get_if<std::int64_t>(&value)) {
    return sqlite3_bind_int64(statement, index, *integer);
  }
  if (const auto *const number = std::get_if<double>(&value)) {
    return sqlite3_bind_double(statement, index, *number);
  }
  return sqlite3_bind_null(statement, index);
}

/**
 * 编译一条 SQL 语句并绑定参数。
 * @param connection SQLite 连接
 * @param sql SQL 语句
 * @param values 按占位符顺序绑定的参数
 * @return 管理 SQLite 语句的指针
 */
auto prepare(
  sqlite3 *const connection,
  const std::string_view sql,
  const std::span<const Value> values
) {
  const std::string text(sql);
  const char *tail = nullptr;
  sqlite3_stmt *handle = nullptr;
  const int result = sqlite3_prepare_v2(connection, text.c_str(), -1, &handle, &tail);
  std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> statement(handle, sqlite3_finalize);
  check_result(result, connection);

  constexpr std::string_view kSqlWhitespace = " \t\r\n\v\f"; // SQL 语句末尾允许的空白
  if (
    !statement || sql.contains('\0')
    || std::string_view(tail).find_first_not_of(kSqlWhitespace) != std::string_view::npos
  ) {
    throw std::invalid_argument("需要一条 SQL 语句");
  }
  if (values.size() != static_cast<std::size_t>(sqlite3_bind_parameter_count(handle))) {
    throw std::invalid_argument("SQL 参数与占位符数量不匹配");
  }
  int index = 1;
  for (const auto &value : values) {
    check_result(bind_value(handle, index++, value), connection);
  }
  return statement;
}

/**
 * 执行语句直到取得一行结果或完成。
 * @param statement SQLite 语句
 * @return 是否取得一行结果
 */
bool step_row(sqlite3_stmt *const statement) {
  const int result = sqlite3_step(statement);
  if (result == SQLITE_ROW) {
    return true;
  }
  if (result != SQLITE_DONE) {
    check_result(result, sqlite3_db_handle(statement));
  }
  return false;
}

/**
 * 执行查询并尝试读取第一行。没有结果列的语句在执行前报错。
 * @param statement SQLite 语句
 * @return 是否取得第一行
 */
bool step_query(sqlite3_stmt *const statement) {
  if (sqlite3_column_count(statement) == 0) {
    throw std::invalid_argument("SQL 查询没有结果列");
  }
  return step_row(statement);
}

/**
 * 复制当前行的文本列。调用方负责处理 SQL NULL。
 * @param statement SQLite 语句
 * @param index 从 0 开始的列序号
 * @return 持有文本副本的字符串
 */
std::string read_text(sqlite3_stmt *const statement, const int index) {
  const auto *const data = sqlite3_column_text(statement, index);
  if (!data) {
    auto *const connection = sqlite3_db_handle(statement);
    check_result(sqlite3_errcode(connection), connection);
    return {};
  }
  const auto size = static_cast<std::size_t>(sqlite3_column_bytes(statement, index));
  return { reinterpret_cast<const char *>(data), size };
}

/**
 * 复制当前行的 BLOB 列。
 * @param statement SQLite 语句
 * @param index 从 0 开始的列序号
 * @return 持有二进制副本的字节数组
 */
std::vector<std::byte> read_blob(sqlite3_stmt *const statement, const int index) {
  const auto *const data = static_cast<const std::byte *>(sqlite3_column_blob(statement, index));
  if (!data) {
    auto *const connection = sqlite3_db_handle(statement);
    if (sqlite3_errcode(connection) == SQLITE_NOMEM) {
      check_result(SQLITE_NOMEM, connection);
    }
    return {};
  }
  return { data, data + sqlite3_column_bytes(statement, index) };
}

/**
 * 按结构体成员名定位结果列，允许查询返回额外的列。
 * @tparam N 成员数量
 * @param statement SQLite 语句
 * @param names 结构体成员名
 * @return 按成员顺序排列的列序号
 */
template <std::size_t N>
std::array<int, N>
find_columns(sqlite3_stmt *const statement, const std::array<std::string_view, N> &names) {
  std::array<int, N> columns;
  columns.fill(-1);
  for (int column = 0; column < sqlite3_column_count(statement); ++column) {
    const char *const name = sqlite3_column_name(statement, column);
    if (!name) {
      check_result(SQLITE_NOMEM, sqlite3_db_handle(statement));
    }
    const auto field = std::ranges::find(names, std::string_view(name));
    if (field == names.end()) {
      continue;
    }
    auto &index = columns[field - names.begin()];
    if (index != -1) {
      throw std::invalid_argument("SQLite 查询结果包含重复列 '" + std::string(*field) + "'");
    }
    index = column;
  }
  for (std::size_t i = 0; i < N; ++i) {
    if (columns[i] == -1) {
      throw std::invalid_argument("SQLite 查询结果缺少列 '" + std::string(names[i]) + "'");
    }
  }
  return columns;
}

/**
 * 检查 SQLite 整数是否可以用目标类型表示。
 * @tparam T 目标整数类型
 * @param value SQLite 整数值
 * @return 是否可以无损转换
 */
template <std::integral T>
bool integer_fits(const std::int64_t value) {
  if constexpr (std::numeric_limits<T>::digits >= std::numeric_limits<std::int64_t>::digits) {
    return std::is_signed_v<T> || value >= 0;
  } else {
    return value >= static_cast<std::int64_t>(std::numeric_limits<T>::lowest())
           && value <= static_cast<std::int64_t>(std::numeric_limits<T>::max());
  }
}

template <class T>
constexpr bool kIsOptional = false; // 普通成员不接受 SQL NULL

template <class T>
constexpr bool kIsOptional<std::optional<T>> = true; // 可空成员接受 SQL NULL

/**
 * 按成员类型读取当前行的对应列。
 * @tparam T 成员类型
 * @param statement SQLite 语句
 * @param index 从 0 开始的列序号
 * @param name 列名，用于报告转换错误
 * @return 已转换的成员值
 */
template <class T>
T read_field(sqlite3_stmt *const statement, const int index, const std::string_view name) {
  const int type = sqlite3_column_type(statement, index);
  if constexpr (kIsOptional<T>) {
    if (type == SQLITE_NULL) {
      return std::nullopt;
    }
    return read_field<typename T::value_type>(statement, index, name);
  } else if constexpr (std::integral<T>) {
    if (type == SQLITE_INTEGER) {
      const auto value = sqlite3_column_int64(statement, index);
      if (!integer_fits<T>(value)) {
        throw std::out_of_range("SQLite 列 '" + std::string(name) + "' 的整数值超出成员范围");
      }
      return static_cast<T>(value);
    }
  } else if constexpr (std::same_as<T, double>) {
    if (type == SQLITE_FLOAT || type == SQLITE_INTEGER) {
      return sqlite3_column_double(statement, index);
    }
  } else if constexpr (std::same_as<T, std::string>) {
    if (type == SQLITE_TEXT) {
      return read_text(statement, index);
    }
  } else if constexpr (std::same_as<T, std::vector<std::byte>>) {
    if (type == SQLITE_BLOB) {
      return read_blob(statement, index);
    }
  } else {
    static_assert(false, "SQLite 查询结构体中存在不支持的成员类型");
  }
  throw std::runtime_error("SQLite 列 '" + std::string(name) + "' 的类型与结构体成员不匹配");
}

/**
 * 按成员声明顺序用当前行构造结构体。
 * @tparam T 结构体类型
 * @tparam I 成员序号
 * @param statement SQLite 语句
 * @param columns 按成员顺序排列的列序号
 * @param members 用于展开的成员序号序列
 * @return 映射后的结构体
 */
template <class T, std::size_t... I>
T read_struct(
  sqlite3_stmt *const statement,
  const std::array<int, sizeof...(I)> &columns,
  [[maybe_unused]] std::index_sequence<I...> members
) {
  using Members = decltype(yuri::reflection::tie(std::declval<T &>()));
  constexpr auto &names = yuri::reflection::get_names<T>;
  return T { read_field<std::remove_cvref_t<std::tuple_element_t<I, Members>>>(
    statement, columns[I], names[I]
  )... };
}

Database::Database(
  const std::filesystem::path &file,
  const std::string_view init_script,
  const std::int64_t schema_version
) : connection_(open_connection(file)) {
  if (query_integer("PRAGMA user_version") >= schema_version) {
    return;
  }

  // 取得写锁后再次检查版本，避免两个进程同时升级。
  execute_script("BEGIN IMMEDIATE");
  try {
    if (query_integer("PRAGMA user_version") < schema_version) {
      execute_script(init_script);
      if (query_integer("PRAGMA user_version") < schema_version) {
        throw std::runtime_error("SQLite 初始化脚本未设置目标数据库版本");
      }
    }
    execute_script("COMMIT");
  } catch (...) {
    sqlite3_exec(connection_.get(), "ROLLBACK", nullptr, nullptr, nullptr);
    throw;
  }
}

void Database::execute(
  const std::string_view sql,
  const std::initializer_list<Value> values
) const {
  const std::lock_guard lock(mutex_);
  const auto statement = prepare(connection_.get(), sql, { values.begin(), values.size() });
  if (sqlite3_column_count(statement.get()) != 0) {
    throw std::invalid_argument("SQL 语句返回了结果行");
  }
  static_cast<void>(step_row(statement.get()));
}

void Database::execute_script(const std::string_view sql) const {
  if (sql.contains('\0')) {
    throw std::invalid_argument("SQL 脚本包含空字符");
  }
  const std::lock_guard lock(mutex_);
  const std::string text(sql);
  check_result(
    sqlite3_exec(connection_.get(), text.c_str(), nullptr, nullptr, nullptr), connection_.get()
  );
}

std::optional<std::string>
Database::query_text(const std::string_view sql, const std::initializer_list<Value> values) const {
  const std::lock_guard lock(mutex_);
  const auto statement = prepare(connection_.get(), sql, { values.begin(), values.size() });
  if (!step_row(statement.get()) || sqlite3_column_type(statement.get(), 0) == SQLITE_NULL) {
    return std::nullopt;
  }
  return read_text(statement.get(), 0);
}

std::optional<std::int64_t> Database::query_integer(
  const std::string_view sql,
  const std::initializer_list<Value> values
) const {
  const std::lock_guard lock(mutex_);
  const auto statement = prepare(connection_.get(), sql, { values.begin(), values.size() });
  if (!step_row(statement.get()) || sqlite3_column_type(statement.get(), 0) == SQLITE_NULL) {
    return std::nullopt;
  }
  return sqlite3_column_int64(statement.get(), 0);
}

template <class T>
std::optional<T>
Database::query_one(const std::string_view sql, const std::initializer_list<Value> values) const {
  return read_one<T>(sql, { values.begin(), values.size() });
}

template <class T>
std::vector<T>
Database::query_all(const std::string_view sql, const std::initializer_list<Value> values) const {
  return read_all<T>(sql, { values.begin(), values.size() });
}

template <class T>
Query<T> Database::query() const {
  return Query<T>(*this);
}

template <class T>
std::optional<T>
Database::read_one(const std::string_view sql, const std::span<const Value> values) const {
  constexpr auto &names = yuri::reflection::get_names<T>;
  static_assert(!names.empty(), "SQLite 查询需要包含成员的结构体");
  const std::lock_guard lock(mutex_);
  const auto statement = prepare(connection_.get(), sql, values);
  const bool has_row = step_query(statement.get());
  const auto columns = find_columns(statement.get(), names);
  if (!has_row) {
    return std::nullopt;
  }
  return read_struct<T>(statement.get(), columns, std::make_index_sequence<names.size()> {});
}

template <class T>
std::vector<T>
Database::read_all(const std::string_view sql, const std::span<const Value> values) const {
  constexpr auto &names = yuri::reflection::get_names<T>;
  static_assert(!names.empty(), "SQLite 查询需要包含成员的结构体");
  const std::lock_guard lock(mutex_);
  const auto statement = prepare(connection_.get(), sql, values);
  bool has_row = step_query(statement.get());
  const auto columns = find_columns(statement.get(), names);
  std::vector<T> rows;
  while (has_row) {
    rows.push_back(
      read_struct<T>(statement.get(), columns, std::make_index_sequence<names.size()> {})
    );
    has_row = step_row(statement.get());
  }
  return rows;
}

template <class T>
template <class Member>
Query<T> &Query<T>::eq(Member T::*const member, const Value value) {
  return add_condition(
    member, std::holds_alternative<std::nullptr_t>(value) ? " IS " : " = ", value
  );
}

template <class T>
template <class Member>
Query<T> &Query<T>::neq(Member T::*const member, const Value value) {
  return add_condition(
    member, std::holds_alternative<std::nullptr_t>(value) ? " IS NOT " : " <> ", value
  );
}

template <class T>
template <class Member>
Query<T> &Query<T>::gt(Member T::*const member, const Value value) {
  return add_condition(member, " > ", value);
}

template <class T>
template <class Member>
Query<T> &Query<T>::gte(Member T::*const member, const Value value) {
  return add_condition(member, " >= ", value);
}

template <class T>
template <class Member>
Query<T> &Query<T>::lt(Member T::*const member, const Value value) {
  return add_condition(member, " < ", value);
}

template <class T>
template <class Member>
Query<T> &Query<T>::lte(Member T::*const member, const Value value) {
  return add_condition(member, " <= ", value);
}

template <class T>
std::vector<T> Query<T>::select() const {
  const auto [sql, values] = build_select();
  return database_->read_all<T>(sql, values);
}

template <class T>
std::optional<T> Query<T>::select_one() const {
  auto [sql, values] = build_select();
  sql += " LIMIT 1";
  return database_->read_one<T>(sql, values);
}

template <class T>
Query<T>::Query(const Database &database) : database_(&database) {
}

template <class T>
template <class Member>
Query<T> &Query<T>::add_condition(
  Member T::*const member,
  const std::string_view comparison,
  const Value value
) {
  const auto name = column_name(member);
  auto stored_value = std::visit(
    []<class V>(const V &item) -> StoredValue {
      if constexpr (std::same_as<V, std::string_view>) {
        return std::string(item);
      } else {
        return item;
      }
    },
    value
  );
  conditions_.push_back({ name, comparison, std::move(stored_value) });
  return *this;
}

template <class T>
std::pair<std::string, std::vector<Value>> Query<T>::build_select() const {
  std::string sql = "SELECT * FROM " + quote_identifier(T::kTableName);
  std::vector<Value> values;
  values.reserve(conditions_.size());
  for (const auto &condition : conditions_) {
    sql += values.empty() ? " WHERE " : " AND ";
    sql += quote_identifier(condition.column);
    sql += condition.comparison;
    sql += '?';
    values.push_back(
      std::visit(
        [](const auto &item) -> Value {
          return item;
        },
        condition.value
      )
    );
  }
  return { std::move(sql), std::move(values) };
}

/**
 * 打开并返回项目共用的数据库连接。
 * @return 项目数据库连接
 */
export Database *instance() {
  constexpr std::int64_t kSchemaVersion = 6; // 按属性名存储全局配置
  constexpr std::string_view kInitScript = R"sql(
CREATE TABLE IF NOT EXISTS song_cache (
  mid TEXT NOT NULL,
  format TEXT NOT NULL,
  file_name TEXT NOT NULL,
  PRIMARY KEY (mid, format)
) WITHOUT ROWID;

CREATE TABLE IF NOT EXISTS user (
    qq          TEXT    NOT NULL PRIMARY KEY,     -- QQ 号
    cookie      TEXT    NOT NULL DEFAULT '',
    nick_name   TEXT    NOT NULL DEFAULT '',
    avatar_url  TEXT    NOT NULL DEFAULT '',
    expires_at  INTEGER NOT NULL                  -- 有效期时间（Unix 时间戳，秒）
);

DROP TABLE IF EXISTS setting;
CREATE TABLE setting (
  key   TEXT PRIMARY KEY,
  value TEXT NOT NULL
) WITHOUT ROWID;

PRAGMA user_version = 6;
)sql";
  static Database instance("yuri-music.db", kInitScript, kSchemaVersion); // 项目数据库服务
  return &instance;
}

/* 不保证初始化 */
export Database *yuri_music_db = instance(); // 项目数据库连接

} // namespace sqlite
