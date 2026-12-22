// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/ibus/xkb_layouts.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "unix/ibus/ibus_config.h"
#include "unix/ibus/ibus_header.h"

// ibusutil.h has no G_BEGIN_DECLS (IBus 1.5.34), so in C++ its functions get
// C++ linkage and do not link. Bind the C symbol under another name.
extern "C" char* AplImeUntranslatedLanguageName(const char* locale) __asm__(
    "ibus_get_untranslated_language_name");

namespace mozc {
namespace ibus {
namespace {

// ISO 639-2 codes, terminological and bibliographic, that have an ISO 639-1
// code. Generated from iso-codes' iso_639-2.json:
//   for each entry with "alpha_2": alpha_3 -> alpha_2, bibliographic -> alpha_2
// Sorted by the three-letter code.
constexpr std::pair<std::string_view, std::string_view> kIso639To1[] = {
    {"aar", "aa"}, {"abk", "ab"}, {"afr", "af"}, {"aka", "ak"}, {"alb", "sq"},
    {"amh", "am"}, {"ara", "ar"}, {"arg", "an"}, {"arm", "hy"}, {"asm", "as"},
    {"ava", "av"}, {"ave", "ae"}, {"aym", "ay"}, {"aze", "az"}, {"bak", "ba"},
    {"bam", "bm"}, {"baq", "eu"}, {"bel", "be"}, {"ben", "bn"}, {"bis", "bi"},
    {"bod", "bo"}, {"bos", "bs"}, {"bre", "br"}, {"bul", "bg"}, {"bur", "my"},
    {"cat", "ca"}, {"ces", "cs"}, {"cha", "ch"}, {"che", "ce"}, {"chi", "zh"},
    {"chu", "cu"}, {"chv", "cv"}, {"cor", "kw"}, {"cos", "co"}, {"cre", "cr"},
    {"cym", "cy"}, {"cze", "cs"}, {"dan", "da"}, {"deu", "de"}, {"div", "dv"},
    {"dut", "nl"}, {"dzo", "dz"}, {"ell", "el"}, {"eng", "en"}, {"epo", "eo"},
    {"est", "et"}, {"eus", "eu"}, {"ewe", "ee"}, {"fao", "fo"}, {"fas", "fa"},
    {"fij", "fj"}, {"fin", "fi"}, {"fra", "fr"}, {"fre", "fr"}, {"fry", "fy"},
    {"ful", "ff"}, {"geo", "ka"}, {"ger", "de"}, {"gla", "gd"}, {"gle", "ga"},
    {"glg", "gl"}, {"glv", "gv"}, {"gre", "el"}, {"grn", "gn"}, {"guj", "gu"},
    {"hat", "ht"}, {"hau", "ha"}, {"heb", "he"}, {"her", "hz"}, {"hin", "hi"},
    {"hmo", "ho"}, {"hrv", "hr"}, {"hun", "hu"}, {"hye", "hy"}, {"ibo", "ig"},
    {"ice", "is"}, {"ido", "io"}, {"iii", "ii"}, {"iku", "iu"}, {"ile", "ie"},
    {"ina", "ia"}, {"ind", "id"}, {"ipk", "ik"}, {"isl", "is"}, {"ita", "it"},
    {"jav", "jv"}, {"jpn", "ja"}, {"kal", "kl"}, {"kan", "kn"}, {"kas", "ks"},
    {"kat", "ka"}, {"kau", "kr"}, {"kaz", "kk"}, {"khm", "km"}, {"kik", "ki"},
    {"kin", "rw"}, {"kir", "ky"}, {"kom", "kv"}, {"kon", "kg"}, {"kor", "ko"},
    {"kua", "kj"}, {"kur", "ku"}, {"lao", "lo"}, {"lat", "la"}, {"lav", "lv"},
    {"lim", "li"}, {"lin", "ln"}, {"lit", "lt"}, {"ltz", "lb"}, {"lub", "lu"},
    {"lug", "lg"}, {"mac", "mk"}, {"mah", "mh"}, {"mal", "ml"}, {"mao", "mi"},
    {"mar", "mr"}, {"may", "ms"}, {"mkd", "mk"}, {"mlg", "mg"}, {"mlt", "mt"},
    {"mon", "mn"}, {"mri", "mi"}, {"msa", "ms"}, {"mya", "my"}, {"nau", "na"},
    {"nav", "nv"}, {"nbl", "nr"}, {"nde", "nd"}, {"ndo", "ng"}, {"nep", "ne"},
    {"nld", "nl"}, {"nno", "nn"}, {"nob", "nb"}, {"nor", "no"}, {"nya", "ny"},
    {"oci", "oc"}, {"oji", "oj"}, {"ori", "or"}, {"orm", "om"}, {"oss", "os"},
    {"pan", "pa"}, {"per", "fa"}, {"pli", "pi"}, {"pol", "pl"}, {"por", "pt"},
    {"pus", "ps"}, {"que", "qu"}, {"roh", "rm"}, {"ron", "ro"}, {"rum", "ro"},
    {"run", "rn"}, {"rus", "ru"}, {"sag", "sg"}, {"san", "sa"}, {"sin", "si"},
    {"slk", "sk"}, {"slo", "sk"}, {"slv", "sl"}, {"sme", "se"}, {"smo", "sm"},
    {"sna", "sn"}, {"snd", "sd"}, {"som", "so"}, {"sot", "st"}, {"spa", "es"},
    {"sqi", "sq"}, {"srd", "sc"}, {"srp", "sr"}, {"ssw", "ss"}, {"sun", "su"},
    {"swa", "sw"}, {"swe", "sv"}, {"tah", "ty"}, {"tam", "ta"}, {"tat", "tt"},
    {"tel", "te"}, {"tgk", "tg"}, {"tgl", "tl"}, {"tha", "th"}, {"tib", "bo"},
    {"tir", "ti"}, {"ton", "to"}, {"tsn", "tn"}, {"tso", "ts"}, {"tuk", "tk"},
    {"tur", "tr"}, {"twi", "tw"}, {"uig", "ug"}, {"ukr", "uk"}, {"urd", "ur"},
    {"uzb", "uz"}, {"ven", "ve"}, {"vie", "vi"}, {"vol", "vo"}, {"wel", "cy"},
    {"wln", "wa"}, {"wol", "wo"}, {"xho", "xh"}, {"yid", "yi"}, {"yor", "yo"},
    {"zha", "za"}, {"zho", "zh"}, {"zul", "zu"},
};

// These treat only ASCII letters and spaces, whatever the locale.
char ToLower(char c) { return 'A' <= c && c <= 'Z' ? c - 'A' + 'a' : c; }

bool EqualsIgnoreCase(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, {}, ToLower, ToLower);
}

std::string_view StripWhitespace(std::string_view text) {
  constexpr std::string_view kWhitespace = " \t\n\v\f\r";
  const size_t start = text.find_first_not_of(kWhitespace);
  if (start == text.npos) {
    return "";
  }
  return text.substr(start, text.find_last_not_of(kWhitespace) - start + 1);
}

// GMarkup callbacks: collects the configItem of each layout and variant under
// <layoutList>. Models and options also have configItems; they are skipped.
struct ParseState {
  std::vector<std::string> stack;
  XkbLayout item;   // The configItem being read.
  XkbLayout layout; // The current layout, for its variants to inherit from.
  std::string text;
  std::vector<XkbLayout> result;

  bool InLayoutList() const {
    return std::find(stack.begin(), stack.end(), "layoutList") != stack.end();
  }
  // The element that the configItem being read belongs to: "layout",
  // "variant" or something else.
  std::string_view ItemOwner() const {
    for (size_t i = stack.size(); i-- > 1;) {
      if (stack[i] == "configItem") {
        return stack[i - 1];
      }
    }
    return "";
  }
};

void StartElement(GMarkupParseContext*, const gchar* name, const gchar**,
                  const gchar**, gpointer data, GError**) {
  ParseState& state = *static_cast<ParseState*>(data);
  state.stack.emplace_back(name);
  state.text.clear();
  if (state.stack.back() == "configItem") {
    state.item = XkbLayout();
  }
}

void EndElement(GMarkupParseContext*, const gchar* name, gpointer data,
                GError**) {
  ParseState& state = *static_cast<ParseState*>(data);
  const std::string element = name;
  if (state.InLayoutList()) {
    const std::string_view owner = state.ItemOwner();
    const bool is_layout = owner == "layout";
    const bool is_variant = owner == "variant";
    const std::string text(StripWhitespace(state.text));
    XkbLayout& item = state.item;
    if (element == "name" && state.stack.size() >= 2 &&
        state.stack[state.stack.size() - 2] == "configItem") {
      (is_layout ? item.layout : item.variant) = text;
    } else if (element == "shortDescription") {
      item.short_description = text;
    } else if (element == "description") {
      item.description = text;
    } else if (element == "iso639Id") {
      item.languages.push_back(text);
    } else if (element == "configItem" && is_layout) {
      state.layout = item;
      state.result.push_back(item);
    } else if (element == "configItem" && is_variant) {
      item.layout = state.layout.layout;
      if (item.short_description.empty()) {
        item.short_description = state.layout.short_description;
      }
      if (item.languages.empty()) {
        item.languages = state.layout.languages;
      }
      state.result.push_back(item);
    }
  }
  state.text.clear();
  state.stack.pop_back();
}

void Text(GMarkupParseContext*, const gchar* text, gsize size, gpointer data,
          GError**) {
  static_cast<ParseState*>(data)->text.append(text, size);
}

}  // namespace

std::vector<XkbLayout> ParseXkbRules(std::string_view xml) {
  constexpr GMarkupParser kParser = {StartElement, EndElement, Text, nullptr,
                                     nullptr};
  ParseState state;
  GMarkupParseContext* context = g_markup_parse_context_new(
      &kParser, static_cast<GMarkupParseFlags>(0), &state, nullptr);
  GError* error = nullptr;
  const bool ok =
      g_markup_parse_context_parse(context, xml.data(), xml.size(), &error) &&
      g_markup_parse_context_end_parse(context, &error);
  g_markup_parse_context_free(context);
  if (!ok) {
    std::cerr << "Cannot parse the XKB rules: "
              << (error ? error->message : "") << std::endl;
    if (error) {
      g_error_free(error);
    }
    return {};
  }
  return std::move(state.result);
}

std::string IbusLanguageCode(std::string_view iso639) {
  const auto it = std::lower_bound(
      std::begin(kIso639To1), std::end(kIso639To1), iso639,
      [](const auto& entry, std::string_view code) {
        return entry.first < code;
      });
  if (it != std::end(kIso639To1) && it->first == iso639) {
    return std::string(it->second);
  }
  return std::string(iso639);
}

std::string AplLongname(std::string_view description,
                        std::string_view language_name) {
  std::string_view head = description;
  std::string_view rest;
  const size_t open = description.find(" (");
  if (open != std::string_view::npos && description.ends_with(')')) {
    head = description.substr(0, open);
    rest = description.substr(open + 2, description.size() - open - 3);
  }
  std::string longname;
  if (!head.empty() && !EqualsIgnoreCase(head, language_name)) {
    longname.append(head).append(", ");
  }
  if (!rest.empty()) {
    longname.append(rest).append(", ");
  }
  longname.append("APL");
  return longname;
}

std::string AplSymbol(std::string_view short_description) {
  std::string symbol(short_description);
  std::ranges::transform(symbol, symbol.begin(), ToLower);
  // U+1D2C U+1D3E U+1D38: MODIFIER LETTER CAPITAL A, P, L.
  return symbol + "ᴬᴾᴸ";
}

std::string AplEngineName(std::string_view layout, std::string_view variant) {
  std::string name = "apl-ime:";
  name.append(layout);
  if (!variant.empty()) {
    name.append(":").append(variant);
  }
  return name;
}

std::vector<Engine> AplLayoutEngines(const std::vector<XkbLayout>& layouts,
                                     const LanguageNameFn& language_name) {
  std::vector<Engine> engines;
  std::set<std::string> names;
  for (const XkbLayout& layout : layouts) {
    if (layout.layout.empty() || layout.languages.empty()) {
      continue;
    }
    const std::string name = AplEngineName(layout.layout, layout.variant);
    if (!names.insert(name).second) {
      continue;
    }
    const std::string_view head =
        std::string_view(layout.description)
            .substr(0, layout.description.find(" ("));
    std::string language = IbusLanguageCode(layout.languages.front());
    std::string name_of_language = language_name(language);
    for (const std::string& iso639 : layout.languages) {
      const std::string code = IbusLanguageCode(iso639);
      std::string code_name = language_name(code);
      if (EqualsIgnoreCase(code_name, head)) {
        language = code;
        name_of_language = std::move(code_name);
        break;
      }
    }

    engines.push_back(
        {.name = name,
         .longname = AplLongname(layout.description, name_of_language),
         .layout = layout.layout,
         .layout_variant = layout.variant,
         .symbol = AplSymbol(layout.short_description.empty()
                                 ? layout.layout
                                 : layout.short_description),
         .language = language});
  }
  return engines;
}

std::vector<Engine> SystemLayoutEngines(bool with_language_names,
                                        const char* rules_path) {
  gchar* contents = nullptr;
  gsize size = 0;
  GError* error = nullptr;
  if (!g_file_get_contents(rules_path, &contents, &size, &error)) {
    std::cerr << "No per-layout engines: " << error->message << std::endl;
    g_error_free(error);
    return {};
  }
  const std::vector<XkbLayout> layouts =
      ParseXkbRules(std::string_view(contents, size));
  g_free(contents);
  return AplLayoutEngines(layouts, [&](std::string_view code) {
    if (!with_language_names) {
      return std::string();
    }
    const std::string code_string(code);
    gchar* name = AplImeUntranslatedLanguageName(code_string.c_str());
    std::string result = name ? name : "";
    g_free(name);
    return result;
  });
}

}  // namespace ibus
}  // namespace mozc
