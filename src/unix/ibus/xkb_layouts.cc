// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "unix/ibus/xkb_layouts.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/log/log.h"
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/string_view.h"
#include "unix/ibus/ibus_config.pb.h"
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
constexpr std::pair<absl::string_view, absl::string_view> kIso639To1[] = {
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
  absl::string_view ItemOwner() const {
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
    const absl::string_view owner = state.ItemOwner();
    const bool is_layout = owner == "layout";
    const bool is_variant = owner == "variant";
    const std::string text(absl::StripAsciiWhitespace(state.text));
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

std::vector<XkbLayout> ParseXkbRules(absl::string_view xml) {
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
    LOG(ERROR) << "Cannot parse the XKB rules: "
               << (error ? error->message : "");
    if (error) {
      g_error_free(error);
    }
    return {};
  }
  return std::move(state.result);
}

std::string IbusLanguageCode(absl::string_view iso639) {
  const auto it = std::lower_bound(
      std::begin(kIso639To1), std::end(kIso639To1), iso639,
      [](const auto& entry, absl::string_view code) {
        return entry.first < code;
      });
  if (it != std::end(kIso639To1) && it->first == iso639) {
    return std::string(it->second);
  }
  return std::string(iso639);
}

std::string AplLongname(absl::string_view description,
                        absl::string_view language_name) {
  absl::string_view head = description;
  absl::string_view rest;
  const size_t open = description.find(" (");
  if (open != absl::string_view::npos && absl::EndsWith(description, ")")) {
    head = description.substr(0, open);
    rest = description.substr(open + 2, description.size() - open - 3);
  }
  std::vector<absl::string_view> parts;
  if (!head.empty() && !absl::EqualsIgnoreCase(head, language_name)) {
    parts.push_back(head);
  }
  if (!rest.empty()) {
    parts.push_back(rest);
  }
  parts.push_back("APL");
  return absl::StrJoin(parts, ", ");
}

std::string AplSymbol(absl::string_view short_description) {
  // U+1D2C U+1D3E U+1D38: MODIFIER LETTER CAPITAL A, P, L.
  return absl::StrCat(absl::AsciiStrToLower(short_description), "ᴬᴾᴸ");
}

std::string AplEngineName(absl::string_view layout, absl::string_view variant) {
  if (variant.empty()) {
    return absl::StrCat("apl-ime:", layout);
  }
  return absl::StrCat("apl-ime:", layout, ":", variant);
}

std::vector<Engine> AplLayoutEngines(const std::vector<XkbLayout>& layouts,
                                     LanguageNameFn language_name) {
  std::vector<Engine> engines;
  absl::flat_hash_set<std::string> names;
  for (const XkbLayout& layout : layouts) {
    if (layout.layout.empty() || layout.languages.empty()) {
      continue;
    }
    const std::string name = AplEngineName(layout.layout, layout.variant);
    if (!names.insert(name).second) {
      continue;
    }
    const absl::string_view head =
        absl::string_view(layout.description)
            .substr(0, layout.description.find(" ("));
    std::string language = IbusLanguageCode(layout.languages.front());
    std::string name_of_language = language_name(language);
    for (const std::string& iso639 : layout.languages) {
      const std::string code = IbusLanguageCode(iso639);
      std::string code_name = language_name(code);
      if (absl::EqualsIgnoreCase(code_name, head)) {
        language = code;
        name_of_language = std::move(code_name);
        break;
      }
    }

    Engine& engine = engines.emplace_back();
    engine.set_name(name);
    engine.set_longname(AplLongname(layout.description, name_of_language));
    engine.set_layout(layout.layout);
    engine.set_layout_variant(layout.variant);
    engine.set_layout_option("");
    engine.set_rank(0);
    engine.set_symbol(AplSymbol(layout.short_description.empty()
                                    ? layout.layout
                                    : layout.short_description));
    engine.set_language(language);
  }
  return engines;
}

std::vector<Engine> SystemLayoutEngines(bool with_language_names,
                                        const char* rules_path) {
  gchar* contents = nullptr;
  gsize size = 0;
  GError* error = nullptr;
  if (!g_file_get_contents(rules_path, &contents, &size, &error)) {
    LOG(WARNING) << "No per-layout engines: " << error->message;
    g_error_free(error);
    return {};
  }
  const std::vector<XkbLayout> layouts =
      ParseXkbRules(absl::string_view(contents, size));
  g_free(contents);
  return AplLayoutEngines(layouts, [&](absl::string_view code) {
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
