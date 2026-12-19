// Copyright 2010-2021, Google Inc.
// Copyright 2026, Dyalog Ltd.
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

#include "win32/base/tsf_profile.h"

#include "win32/base/display_name_resource.h"

namespace mozc {
namespace win32 {

namespace {

#ifdef GOOGLE_JAPANESE_INPUT_BUILD

// {D5A86FD5-5308-47EA-AD16-9C4EB160EC3C}
static const GUID kGoogleJapaneseInputTextService = {
    0xd5a86fd5,
    0x5308,
    0x47ea,
    {0xad, 0x16, 0x9c, 0x4e, 0xb1, 0x60, 0xec, 0x3c}};

// {773EB24E-CA1D-4B1B-B420-FA985BB0B80D}
static const GUID kGoogleJapaneseInputProfile = {
    0x773eb24e,
    0xca1d,
    0x4b1b,
    {0xb4, 0x20, 0xfa, 0x98, 0x5b, 0xb0, 0xb8, 0x0d}};

#else  // GOOGLE_JAPANESE_INPUT_BUILD

// {DBD48670-8B9A-42BF-9726-CB6C1433F8B7}
static const GUID kAplImeTextService = {
    0xdbd48670,
    0x8b9a,
    0x42bf,
    {0x97, 0x26, 0xcb, 0x6c, 0x14, 0x33, 0xf8, 0xb7}};

// {BC87A71D-1DD9-4F7B-BC72-1741B7E9041B}
static const GUID kAplImeProfile = {
    0xbc87a71d,
    0x1dd9,
    0x4f7b,
    {0xbc, 0x72, 0x17, 0x41, 0xb7, 0xe9, 0x04, 0x1b}};

#endif  // GOOGLE_JAPANESE_INPUT_BUILD

// Represents the language ID of this text service.
const LANGID kTextServiceLanguage =
    MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_UK);

// The languages the IME is registered under: the one place this list lives.
// The APL glyphs are found by physical key, so the IME works with any
// language whose keyboards are Latin-script typewriter layouts; under each,
// plain typing follows that language's own keyboard. Registration is
// switched off by default (see TsfRegistrar::RegisterProfiles), so an entry
// costs nothing for people who do not have that language. The list covers
// the countries Dyalog APL is used in (the UK, the US, Canada in English and
// French, Ireland, France, Germany, Denmark, the Nordics and the rest of
// Europe) and the other European and Latin-script languages of Windows'
// keyboard settings. Add a language here to offer the IME under it.
constexpr LANGID kSupportedLanguages[] = {
    // English
    0x0809,  // en-GB
    0x0409,  // en-US
    0x1009,  // en-CA
    0x0C09,  // en-AU
    0x1409,  // en-NZ
    0x1809,  // en-IE
    0x1C09,  // en-ZA
    0x4009,  // en-IN
    0x4809,  // en-SG
    // French
    0x040C,  // fr-FR
    0x0C0C,  // fr-CA
    0x080C,  // fr-BE
    0x100C,  // fr-CH
    0x140C,  // fr-LU
    // German
    0x0407,  // de-DE
    0x0C07,  // de-AT
    0x0807,  // de-CH
    0x1007,  // de-LU
    // Nordic
    0x0406,  // da-DK
    0x041D,  // sv-SE
    0x081D,  // sv-FI
    0x040B,  // fi-FI
    0x0414,  // nb-NO
    0x0814,  // nn-NO
    0x040F,  // is-IS
    // Other Western European
    0x0413,  // nl-NL
    0x0813,  // nl-BE
    0x0410,  // it-IT
    0x0810,  // it-CH
    0x0C0A,  // es-ES
    0x080A,  // es-MX
    0x540A,  // es-US
    0x0403,  // ca-ES
    0x0816,  // pt-PT
    0x0416,  // pt-BR
    0x083C,  // ga-IE
    0x0452,  // cy-GB
    0x043A,  // mt-MT
    // Central and Eastern European (Latin script)
    0x0415,  // pl-PL
    0x0405,  // cs-CZ
    0x041B,  // sk-SK
    0x040E,  // hu-HU
    0x0424,  // sl-SI
    0x041A,  // hr-HR
    0x0418,  // ro-RO
    0x0425,  // et-EE
    0x0426,  // lv-LV
    0x0427,  // lt-LT
    0x041F,  // tr-TR
};

}  // namespace

const GUID& TsfProfile::GetTextServiceGuid() {
#ifdef GOOGLE_JAPANESE_INPUT_BUILD
  return kGoogleJapaneseInputTextService;
#else   // GOOGLE_JAPANESE_INPUT_BUILD
  return kAplImeTextService;
#endif  // GOOGLE_JAPANESE_INPUT_BUILD
}

const GUID& TsfProfile::GetProfileGuid() {
#ifdef GOOGLE_JAPANESE_INPUT_BUILD
  return kGoogleJapaneseInputProfile;
#else   // GOOGLE_JAPANESE_INPUT_BUILD
  return kAplImeProfile;
#endif  // GOOGLE_JAPANESE_INPUT_BUILD
}

LANGID TsfProfile::GetLangId() { return kTextServiceLanguage; }

std::span<const LANGID> TsfProfile::GetSupportedLangIds() {
  return kSupportedLanguages;
}

int TsfProfile::GetIconIndex() { return 0; }

int TsfProfile::GetDescriptionTextIndex() {
  return IDS_TEXTSERVICE_DISPLAYNAME_SYNONYM;
}

}  // namespace win32
}  // namespace mozc
