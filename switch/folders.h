#pragma once
#include <cstdint>
#include <filesystem>

// The port's folders beside the .nro:
//   save/progress/   the game's saves (the Xbox's E:\UDATA\<title>): what to back up
//   save/data/       what the game keeps for itself on the Xbox's hard disk (E:\TDATA\<title>)
//   cache/           the rest of the Xbox's hard disk (its cache drives) and the shader list: safe to delete
namespace sw {

struct Folders {
    std::filesystem::path saves, title_data, cache;
};

Folders SetUpFolders(const std::filesystem::path& dir);

}  // namespace sw
