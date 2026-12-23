#include "switch/folders.h"

#include <system_error>

#include "core/log.h"

namespace fs = std::filesystem;

namespace sw {

Folders SetUpFolders(const fs::path& dir) {
    Folders f{dir / "save" / "progress", dir / "save" / "data", dir / "cache"};
    std::error_code ec;
    for (const fs::path& p : {f.saves, f.title_data, f.cache}) fs::create_directories(p, ec);
    LOGI("folders: saves in %s, the game's data in %s, cache in %s", f.saves.string().c_str(),
         f.title_data.string().c_str(), f.cache.string().c_str());
    return f;
}

}  // namespace sw
