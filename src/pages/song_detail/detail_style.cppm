export module pages:detail_style;

import std;
import yuri.graphics;

using namespace yuri::graphics;

namespace pages {

/**
 * 详情页使用比例字体，单独缓存正文字体和粗体，避免改动全局界面及桌面歌词。
 * @param bold 是否使用粗体
 * @param latin 是否仅含西文
 */
TypefacePtr load_detail_face(const bool bold, const bool latin) {
#ifdef _WIN32
  const auto path =
    latin ? (bold ? "C:/Windows/Fonts/segoeuib.ttf" : "C:/Windows/Fonts/segoeui.ttf") :
            (bold ? "C:/Windows/Fonts/msyhbd.ttc" : "C:/Windows/Fonts/msyh.ttc");
#elifdef __ANDROID__
  const auto path =
    latin ? (bold ? "/system/fonts/Roboto-Bold.ttf" : "/system/fonts/Roboto-Regular.ttf") :
            "/system/fonts/NotoSansCJK-Regular.ttc";
#else
  const auto path =
    latin ? (bold ? "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" :
                    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf") :
            (bold ? "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc" :
                    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
#endif
  if (auto face = Typeface::load_from_file(path)) return face;
  return (bold ? font::bold_font() : font::default_font()).typeface();
}

/**
 * 生成专辑信息、歌词及播放时间使用的字体。
 * @param size 逻辑字号
 * @param bold 是否强调
 * @param text 根据文字选择中西文字体
 */
export Font detail_font(const float size, const bool bold, const std::string_view text) {
  static const std::array kFaces { load_detail_face(false, false),
                                   load_detail_face(true, false),
                                   load_detail_face(false, true),
                                   load_detail_face(true, true) }; // 中文和西文的常规、粗体字面
  // 西文中的弯引号、重音字母和破折号沿用比例字体。
  const bool latin = std::ranges::none_of(text, [](const unsigned char c) {
    return c >= 0xe3;
  });
  auto typeface = kFaces[(latin ? 2 : 0) + (bold ? 1 : 0)];
#ifdef _WIN32
  // 微软雅黑不覆盖所有韩文音节。UTF-8 的完整三字节音节按码点有序。
  for (std::size_t i = 0; i + 3 <= text.size(); ++i) {
    const auto syllable = text.substr(i, 3);
    if (syllable < "가" || syllable > "힣") continue;
    static const std::array kKorean {
      Typeface::load_from_file("C:/Windows/Fonts/malgun.ttf"),
      Typeface::load_from_file("C:/Windows/Fonts/malgunbd.ttf")
    }; // 韩文常规和粗体
    if (kKorean[bold]) typeface = kKorean[bold];
    break;
  }
#endif
  Font face(typeface, size);
  face.set_hinting(false);
  face.set_subpixel(true);
  return face;
}

} // namespace pages
