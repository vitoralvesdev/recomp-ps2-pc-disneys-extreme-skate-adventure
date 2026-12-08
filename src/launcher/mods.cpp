#include "mods.h"

#include "json.h"

namespace ds {

fs::path modsDirectory(const fs::path& exeDir) { return exeDir / L"mods"; }

std::vector<LanguageOption> listLanguages(const fs::path& modsDir) {
    std::vector<LanguageOption> out;
    std::vector<uint8_t> bytes;
    std::wstring error;
    const fs::path manifest = modsDir / L"idiomas" / L"mod.json";
    std::error_code ec;
    if (!fs::exists(manifest, ec)) return out;
    if (!readFileBytes(manifest, bytes, 256 * 1024, error)) return out;
    std::string text(bytes.begin(), bytes.end());
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    const auto root = Json::parse(text);
    if (!root || !root->isObject()) return out;
    const Json* languages = root->get("idiomas");
    if (!languages || !languages->isArray()) return out;
    for (const Json& item : languages->array) {
        if (!item.isObject()) continue;
        const std::string code = item.stringOr("codigo");
        const std::string name = item.stringOr("nome", code);
        if (code.empty() || code == "en") continue;
        out.push_back({toWide(code), toWide(name)});
        if (out.size() >= 15) break;  // o seletor codifica o índice em 4 bits (0 = inglês)
    }
    return out;
}

} // namespace ds
