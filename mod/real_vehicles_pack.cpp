// GTA VI Real Vehicles Pack — native PengVIn mod.
//
// Mounts the 157-vehicle OpenSix Lite overlay (levels.rpf / packs.rpf) and the
// BMW M5 E60 engine audio swap without changing the title's original archives.
//
// The archive overlay is shown to the title with PengVIn's file overlay API
// (cloned archives with the o6tail data appended before the trailer). The
// runtime table redirects and additions from opensix-lite.txt are applied to
// the title's decrypted table copies in memory, adapting OpenSix's larp plugin
// (GPL-3.0-or-later) to PengVIn's native mod ABI.

#include "pengvin_mod.h"
#include "sha256.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <zlib.h>

namespace fs = std::filesystem;

namespace {

constexpr uint8_t LOG_ERROR = PENGVIN_LOG_ERROR;
constexpr uint8_t LOG_WARN = PENGVIN_LOG_WARN;
constexpr uint8_t LOG_INFO = PENGVIN_LOG_INFO;

const pengvin_host_api_t* g_host = nullptr;
std::string g_mod_dir;
std::string g_title_dir;
uint8_t* g_base = nullptr;
std::atomic<bool> g_stopping{false};
std::thread g_worker;
pengvin_file_watcher_t g_watcher{};
uint64_t g_watcher_handle = 0;
uint64_t g_overlay_levels = 0;
uint64_t g_overlay_packs = 0;

void log_msg(uint8_t level, const char* fmt, ...) {
    if (!g_host || !g_host->log) return;
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    size_t len = static_cast<size_t>(n);
    if (len >= sizeof(buf)) len = sizeof(buf) - 1;
    pengvin_utf8_t text{reinterpret_cast<const uint8_t*>(buf), len};
    g_host->log(g_host->ctx, level, text);
}

std::string utf8_string(const pengvin_utf8_t& value) {
    if (!value.data || value.len == 0) return {};
    return std::string(reinterpret_cast<const char*>(value.data), value.len);
}

// ---------------------------------------------------------------------------
// OpenSix Lite manifest types

struct Redirect {
    uint64_t archive = 0;
    uint32_t recordAt = 0;
    uint32_t rowAt = 0;
    std::vector<uint8_t> record;
    std::vector<uint8_t> items;
    uint8_t kind = 0;
    bool recordOnly = false;
    bool done = false;
    std::vector<uint8_t*> copies;
};

struct Addition {
    uint8_t rowKind = 2;
    std::vector<uint8_t> items;
    std::vector<std::pair<uint64_t, std::vector<uint8_t>>> rows;
};

struct ArchiveAdditions {
    uint64_t archive = 0;
    std::vector<Addition> entries;
    bool done = false;
    bool namedLookup = false;
};

struct LongChunkList {
    uint32_t recordAt = 0, rowAt = 0;
    uint8_t kind = 0;
    std::vector<uint8_t> record, items;
};

std::vector<Redirect> g_redirects;
std::vector<ArchiveAdditions> g_additions;
std::mutex g_redirects_mutex;
std::mutex g_setup_mutex;
bool g_has_additions = false;
bool g_named_lookup = false;

constexpr uint64_t kChunkColumn = 0xE0C12D7A5D4884C5;
constexpr uint64_t kDependenciesColumn = 0x97C27D974803FFEC;
constexpr uint64_t kFloatListColumn = 0xD07A10F04686160D;
constexpr uint64_t kNameColumn = 0x73BCB72DCE74F11F;
constexpr uint64_t kResourceColumn = 0xBA180AFB232D1B4B;
constexpr uint16_t kTrailerFlag = 1;

bool hex_decode(const std::string& text, std::vector<uint8_t>& out) {
    if (text.size() % 2) return false;
    out.clear();
    out.reserve(text.size() / 2);
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < text.size(); i += 2) {
        int hi = nibble(text[i]), lo = nibble(text[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

bool parse_hex_u64(const std::string& text, uint64_t& value) {
    if (text.empty()) return false;
    char* end = nullptr;
    errno = 0;
    unsigned long long parsed = std::strtoull(text.c_str(), &end, 16);
    if (errno || !end || *end) return false;
    value = static_cast<uint64_t>(parsed);
    return true;
}

std::vector<std::string> split_fields(const std::string& line) {
    std::vector<std::string> fields;
    size_t at = 0;
    while (at < line.size()) {
        while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) ++at;
        if (at >= line.size()) break;
        size_t start = at;
        while (at < line.size() && line[at] != ' ' && line[at] != '\t') ++at;
        fields.push_back(line.substr(start, at - start));
    }
    return fields;
}

const std::vector<uint8_t>* row_of(const Addition& addition, uint64_t id) {
    for (const auto& [column, row] : addition.rows)
        if (column == id) return &row;
    return nullptr;
}

bool load_manifest() {
    fs::path path = fs::path(g_mod_dir) / "opensix-lite.txt";
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        log_msg(LOG_ERROR, "cannot read manifest: %s", path.string().c_str());
        return false;
    }
    std::string line;
    bool named_lookup = false;
    size_t bad_lines = 0;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos) continue;
        std::string text = line.substr(first);
        if (text.rfind("# pack ", 0) == 0) {
            named_lookup = text == "# pack asset-addons";
            continue;
        }
        if (text.rfind("redirect ", 0) == 0) {
            auto fields = split_fields(text);
            if (fields.size() != 7) { ++bad_lines; continue; }
            Redirect r;
            bool record_only = fields[3] == "-" && fields[6] == "-";
            std::vector<uint8_t> kind;
            uint64_t rec_at = 0, row_at = 0;
            if (!parse_hex_u64(fields[1], r.archive) ||
                !parse_hex_u64(fields[2], rec_at) ||
                (!record_only && !parse_hex_u64(fields[3], row_at)) ||
                !hex_decode(fields[4], r.record) || r.record.size() < 20 ||
                !hex_decode(fields[5], kind) || kind.size() != 1 ||
                (!record_only && (!hex_decode(fields[6], r.items) || r.items.empty() || r.items.size() % 8))) {
                ++bad_lines;
                continue;
            }
            if (rec_at > 0xFFFFFFFFull || row_at > 0xFFFFFFFFull) { ++bad_lines; continue; }
            r.recordAt = static_cast<uint32_t>(rec_at);
            r.rowAt = static_cast<uint32_t>(row_at);
            r.kind = kind[0];
            r.recordOnly = record_only;
            // Later lines for the same record replace earlier ones.
            for (size_t i = 0; i < g_redirects.size(); ++i)
                if (g_redirects[i].archive == r.archive && g_redirects[i].recordAt == r.recordAt) {
                    g_redirects.erase(g_redirects.begin() + static_cast<long>(i));
                    break;
                }
            g_redirects.push_back(std::move(r));
        } else if (text.rfind("add ", 0) == 0) {
            auto fields = split_fields(text);
            Addition a;
            bool ok = fields.size() >= 5;
            std::vector<uint8_t> kind;
            if (ok) ok = hex_decode(fields[2], kind) && kind.size() == 1;
            if (ok) {
                if (fields[3] == "-") {
                    ok = kind[0] == 0;
                } else {
                    ok = hex_decode(fields[3], a.items) && !a.items.empty() && a.items.size() % 8 == 0;
                }
            }
            for (size_t i = 4; ok && i < fields.size(); ++i) {
                size_t equals = fields[i].find('=');
                std::vector<uint8_t> row;
                ok = equals == 16 && hex_decode(fields[i].substr(equals + 1), row) && !row.empty();
                if (ok) {
                    uint64_t column = 0;
                    ok = parse_hex_u64(fields[i].substr(0, equals), column);
                    if (ok) a.rows.emplace_back(column, std::move(row));
                }
            }
            uint64_t archive = 0;
            if (!ok || !parse_hex_u64(fields[1], archive)) { ++bad_lines; continue; }
            a.rowKind = kind[0];
            ArchiveAdditions* group = nullptr;
            for (auto& g : g_additions)
                if (g.archive == archive) group = &g;
            if (!group) {
                g_additions.push_back({});
                group = &g_additions.back();
                group->archive = archive;
            }
            group->namedLookup = group->namedLookup || named_lookup;
            // Two additions of the same name in an archive are the same entry.
            if (const auto* name = row_of(a, kNameColumn)) {
                for (size_t i = 0; i < group->entries.size(); ++i)
                    if (const auto* other = row_of(group->entries[i], kNameColumn); other && *other == *name) {
                        group->entries.erase(group->entries.begin() + static_cast<long>(i));
                        break;
                    }
            }
            group->entries.push_back(std::move(a));
        }
    }
    g_named_lookup = named_lookup;
    for (const auto& g : g_additions)
        if (g.namedLookup) g_named_lookup = true;
    g_has_additions = !g_additions.empty();
    if (bad_lines)
        log_msg(LOG_WARN, "ignored %zu invalid manifest line(s)", bad_lines);
    log_msg(LOG_INFO, "manifest: %zu redirect(s), %zu new entr%s in %zu archive(s)",
            g_redirects.size(), [&] {
                size_t count = 0;
                for (const auto& g : g_additions) count += g.entries.size();
                return count;
            }(), [&] {
                size_t count = 0;
                for (const auto& g : g_additions) count += g.entries.size();
                return count == 1 ? "y" : "ies";
            }(), g_additions.size());
    return true;
}

// ---------------------------------------------------------------------------
// Runtime archive table redirects and additions (ported from OpenSix larp plugin)

uint32_t joaat(std::string_view text) {
    uint32_t hash = 0;
    for (char raw : text) {
        char c = raw;
        if (c >= 'A' && c <= 'Z') c = char(c + ('a' - 'A'));
        hash += static_cast<uint8_t>(c);
        hash += hash << 10;
        hash ^= hash >> 6;
    }
    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;
    return hash;
}

struct Store {
    const char* name;
    uint32_t hash;
    uint32_t kind;
    uint32_t added;
    std::atomic<uint32_t> told{0};
};

Store g_stores[] = {
    {"DrawableStore", 0, 2, 0},
    {"FragmentStore", 0, 3, 0},
    {"DwdStore", 0, 4, 0},
    {"TxdStore", 0, 5, 0},
    {"MetaDataStore", 0, 11, 0},
    {"ClipStore", 0, 67, 0},
    {"PtFxAssetStore", 0, 72, 0},
    {"MapTypesStore", 0, 74, 0},
    {"AnimStore", 0, 78, 0},
    {"KitMetaDataStore", 0, 113, 0},
};

bool readable_object(const uint8_t* address, size_t bytes) {
    if (!g_host || !g_host->regions.query) return false;
    auto start = reinterpret_cast<uintptr_t>(address);
    if (start < 0x10000 || (start & 7) != 0) return false;
    pengvin_memory_region_t region{};
    region.size = sizeof(region);
    if (!g_host->regions.query(g_host->regions.ctx, start, &region)) return false;
    if (region.state != PENGVIN_MEM_COMMIT) return false;
    if ((region.protect & 0x100u) || (region.protect & 0x01u)) return false;
    if (region.protect == 0x10u) return false;
    uintptr_t region_start = static_cast<uintptr_t>(region.base);
    if (start < region_start) return false;
    uint64_t offset = start - region_start;
    return bytes <= region.region_size && uint64_t(bytes) <= region.region_size - offset;
}

bool table_redirect_apply(Redirect& r, uint8_t* header) {
    uint8_t* table = header + 0x40;
    uint32_t payload = 0;
    std::memcpy(&payload, header + 4, sizeof(payload));
    if (payload < 0x40) return false;
    if (uint64_t(r.recordAt) + r.record.size() > payload - 0x40) return false;
    if (!r.recordOnly && uint64_t(r.rowAt) + 8 > payload - 0x40) return false;
    uint8_t* row = table + r.rowAt;
    if (std::memcmp(table + r.recordAt, r.record.data(), r.record.size()) == 0)
        return false;
    if (r.recordOnly) {
        if (std::memcmp(table + r.recordAt + 5, r.record.data() + 5, 3) != 0) return false;
        std::memcpy(table + r.recordAt, r.record.data(), r.record.size());
        return true;
    }
    if (row[6] != 8 || row[7] != r.kind) return false;
    uint32_t oldOffset = 0;
    uint16_t oldCount = 0;
    std::memcpy(&oldOffset, row, 4);
    std::memcpy(&oldCount, row + 4, 2);
    // If the new chunk list does not fit the entry's own row, the table is
    // copied with room by ExtendAtSetup / LongChunkLists just after this.
    if (r.items.size() / 8 > oldCount) return false;
    uint8_t* items = row + oldOffset;
    std::memcpy(items, r.items.data(), r.items.size());
    std::memcpy(table + r.recordAt, r.record.data(), r.record.size());
    uint32_t offset = static_cast<uint32_t>(items - row);
    uint16_t count = static_cast<uint16_t>(r.items.size() / 8);
    uint8_t newRow[8];
    std::memcpy(newRow, &offset, 4);
    std::memcpy(newRow + 4, &count, 2);
    newRow[6] = 8;
    newRow[7] = r.kind;
    std::memcpy(row, newRow, 8);
    return true;
}

void apply_redirects(uint8_t* header) {
    if (!header) return;
    uint64_t id = 0;
    std::memcpy(&id, header + 0x10, sizeof(id));
    static std::unordered_set<uint64_t> logged;
    size_t matched = 0, applied = 0;
    {
        std::lock_guard<std::mutex> lock(g_redirects_mutex);
        for (auto& r : g_redirects) {
            if (r.archive != id) continue;
            ++matched;
            if (table_redirect_apply(r, header)) {
                ++applied;
                r.done = true;
                r.copies.push_back(header);
            }
        }
    }
    if (matched && applied) {
        std::lock_guard<std::mutex> lock(g_setup_mutex);
        if (logged.insert(id).second)
            log_msg(LOG_INFO, "Redirects: archive %016llX applied %zu/%zu entry redirect(s)",
                    static_cast<unsigned long long>(id), applied, matched);
    }
}

std::vector<LongChunkList> long_chunk_lists(const uint8_t* header) {
    std::vector<LongChunkList> list;
    if (!header) return list;
    const uint8_t* table = header + 0x40;
    uint32_t payload = 0;
    uint64_t id = 0;
    std::memcpy(&payload, header + 4, 4);
    std::memcpy(&id, header + 0x10, 8);
    std::lock_guard<std::mutex> lock(g_redirects_mutex);
    for (const auto& r : g_redirects) {
        if (r.archive != id || r.recordOnly) continue;
        if (uint64_t(r.recordAt) + r.record.size() > payload - 0x40) continue;
        if (uint64_t(r.rowAt) + 8 > payload - 0x40) continue;
        const uint8_t* row = table + r.rowAt;
        uint16_t count = 0;
        std::memcpy(&count, row + 4, 2);
        if (row[6] == 8 && row[7] == r.kind && r.items.size() / 8 > count)
            list.push_back({r.recordAt, r.rowAt, r.kind, r.record, r.items});
    }
    return list;
}

void long_chunk_list_placed(uint64_t archive, uint32_t recordAt) {
    std::lock_guard<std::mutex> lock(g_redirects_mutex);
    for (auto& r : g_redirects)
        if (r.archive == archive && r.recordAt == recordAt)
            r.done = true;
}

struct SetupExtension {
    uint8_t* header;
    uint32_t first;
    bool atSetup;
    bool namedLookup;
};

std::vector<SetupExtension> g_setup_extensions;
std::atomic<bool> g_at_mount{false};

uint32_t read_u32(const uint8_t* address) {
    uint32_t value = 0;
    std::memcpy(&value, address, sizeof(value));
    return value;
}

uint32_t read_index(const uint8_t* list, uint32_t at, uint8_t width) {
    if (width == 1) return list[at] == 0xFF ? 0xFFFFFFFFu : list[at];
    if (width == 2) {
        uint16_t value = 0;
        std::memcpy(&value, list + at * 2, 2);
        return value == 0xFFFF ? 0xFFFFFFFFu : value;
    }
    uint32_t value = 0;
    std::memcpy(&value, list + at * 4, 4);
    return value;
}

void write_index(uint8_t* list, uint32_t at, uint8_t width, uint32_t value) {
    if (width == 1) {
        list[at] = static_cast<uint8_t>(value);
    } else if (width == 2) {
        uint16_t v = static_cast<uint16_t>(value);
        std::memcpy(list + at * 2, &v, 2);
    } else {
        std::memcpy(list + at * 4, &value, 4);
    }
}

bool is_auxiliary_list(uint64_t id) {
    return id == kDependenciesColumn || id == kFloatListColumn;
}

bool list_size(uint64_t id, const uint8_t* row, size_t& size) {
    uint32_t packed = read_u32(row + 4);
    if (id == kChunkColumn) {
        size = size_t(packed & 0xFFFF) * size_t(row[6]);
    } else if (id == kFloatListColumn) {
        size = size_t(packed) * sizeof(float);
    } else {
        uint32_t count = packed & 0x1FFFFFFF;
        uint32_t indexWidth = packed >> 29;
        if (count && indexWidth != 1 && indexWidth != 2 && indexWidth != 4) return false;
        size = size_t(count) * indexWidth;
    }
    return true;
}

bool extended_at_setup(uint8_t* packfile, uint32_t& first) {
    bool found = false;
    std::lock_guard<std::mutex> lock(g_setup_mutex);
    uint8_t* header = *reinterpret_cast<uint8_t**>(packfile + 0x30);
    for (const auto& x : g_setup_extensions)
        if (x.header == header && x.atSetup) {
            first = x.first;
            found = true;
            break;
        }
    return found;
}

bool extend_table(uint8_t* packfile, const ArchiveAdditions& group, bool atSetup, uint32_t& first) {
    if (group.namedLookup && !g_named_lookup) return false;
    const auto& added = group.entries;
    uint8_t* header = *reinterpret_cast<uint8_t**>(packfile + 0x30);
    uint8_t* descriptors = *reinterpret_cast<uint8_t**>(packfile + 0x48);
    uint8_t* list = *reinterpret_cast<uint8_t**>(packfile + 0x50);
    uint8_t* data = *reinterpret_cast<uint8_t**>(packfile + 0x58);
    if (!readable_object(header, 0x40) || !readable_object(descriptors, 24) ||
        !readable_object(list, 1) || !readable_object(data, 1))
        return false;
    uint16_t columns = *reinterpret_cast<uint16_t*>(header + 0x20);
    uint16_t elsewhere = *reinterpret_cast<uint16_t*>(header + 0x22);
    uint32_t entries = *reinterpret_cast<uint32_t*>(header + 0x24);
    uint8_t width = header[0x2C];
    uint32_t inTable = columns - elsewhere;
    uint32_t total = entries + static_cast<uint32_t>(added.size());
    if (columns == 0 || columns > 16 || inTable == 0 || total >= 0xFFFF ||
        (width != 1 && width != 2 && width != 4) ||
        (width == 1 && total >= 0xFF) || (width == 2 && total >= 0xFFFF))
        return false;
    if (!readable_object(descriptors, size_t(columns) * 24)) return false;

    struct Column {
        uint64_t id;
        uint32_t count, offset;
        uint16_t rowSize, flags;
        uint32_t newOffset, newCount;
        size_t listStart = std::numeric_limits<size_t>::max(), listEnd = 0, relocatedListStart = 0;
    };
    std::vector<Column> cols(columns);
    for (uint32_t c = 0; c < columns; ++c) {
        uint8_t* d = descriptors + c * 24;
        std::memcpy(&cols[c].id, d, 8);
        std::memcpy(&cols[c].count, d + 8, 4);
        std::memcpy(&cols[c].offset, d + 12, 4);
        std::memcpy(&cols[c].rowSize, d + 16, 2);
        std::memcpy(&cols[c].flags, d + 18, 2);
        cols[c].newCount = cols[c].count;
    }
    std::vector<uint32_t> tableColumns;
    for (uint32_t c = 0; c < columns; ++c)
        if (!(cols[c].flags & kTrailerFlag)) tableColumns.push_back(c);
    if (tableColumns.size() != inTable) return false;

    std::vector<std::vector<uint32_t>> newRows(added.size(), std::vector<uint32_t>(inTable, 0xFFFFFFFF));
    int chunkColumn = -1;
    for (uint32_t k = 0; k < inTable; ++k) {
        Column& col = cols[tableColumns[k]];
        if ((col.id == kChunkColumn || is_auxiliary_list(col.id)) && col.rowSize != 8) return false;
        if (col.id == kChunkColumn) chunkColumn = static_cast<int>(k);
        if (is_auxiliary_list(col.id)) continue;
        for (size_t e = 0; e < added.size(); ++e) {
            bool has = col.id == kChunkColumn && !added[e].items.empty();
            for (const auto& [id, row] : added[e].rows)
                if (id == col.id) {
                    if (row.size() != col.rowSize) return false;
                    has = true;
                }
            if (has) newRows[e][k] = col.newCount++;
        }
    }
    if (chunkColumn < 0) {
        for (const auto& a : added)
            if (!a.items.empty()) return false;
    }

    size_t unresolvedAuxiliary = 0;
    for (size_t e = 0; e < added.size(); ++e) {
        struct AuxiliaryRow { uint32_t column; const uint8_t* bytes; uint32_t found = 0xFFFFFFFF; };
        std::vector<AuxiliaryRow> auxiliary;
        for (uint32_t k = 0; k < inTable; ++k) {
            const Column& col = cols[tableColumns[k]];
            if (!is_auxiliary_list(col.id)) continue;
            for (const auto& [id, row] : added[e].rows)
                if (id == col.id) {
                    if (row.size() != col.rowSize) return false;
                    auxiliary.push_back({k, row.data()});
                }
        }
        if (auxiliary.empty()) continue;
        bool found = false, ambiguous = false;
        for (uint32_t stock = 0; stock < entries; ++stock) {
            bool match = true;
            for (const auto& aux : auxiliary) {
                const Column& col = cols[tableColumns[aux.column]];
                uint32_t index = read_index(list, stock * inTable + aux.column, width);
                if (!(index < col.count) ||
                    std::memcmp(data + col.offset + size_t(index) * col.rowSize, aux.bytes, col.rowSize) != 0) {
                    match = false;
                    break;
                }
            }
            if (!match) continue;
            for (auto& aux : auxiliary) {
                uint32_t index = read_index(list, stock * inTable + aux.column, width);
                if (found && aux.found != index) ambiguous = true;
                aux.found = index;
            }
            if (ambiguous) break;
            found = true;
        }
        if (!found || ambiguous) {
            ++unresolvedAuxiliary;
            continue;
        }
        for (const auto& aux : auxiliary)
            newRows[e][aux.column] = aux.found;
    }
    if (unresolvedAuxiliary)
        log_msg(LOG_WARN, "Additions: archive %016llX: %zu addon(s) have auxiliary lists with no unique stock template",
                static_cast<unsigned long long>(group.archive), unresolvedAuxiliary);

    uint32_t payloadStart = read_u32(header + 4);
    if (payloadStart < 0x40) return false;
    size_t tableCapacity = payloadStart - 0x40;
    for (uint32_t k = 0; k < inTable; ++k) {
        Column& col = cols[tableColumns[k]];
        if (col.offset + size_t(col.count) * col.rowSize > tableCapacity) return false;
        if (col.id != kChunkColumn && !is_auxiliary_list(col.id)) continue;
        for (uint32_t r = 0; r < col.count; ++r) {
            size_t rowOffset = col.offset + size_t(r) * col.rowSize;
            const uint8_t* row = data + rowOffset;
            size_t length = 0;
            size_t start = rowOffset + read_u32(row);
            if (!list_size(col.id, row, length) ||
                (length && (start > tableCapacity || length > tableCapacity - start)))
                return false;
            if (length) {
                col.listStart = std::min(col.listStart, start);
                col.listEnd = std::max(col.listEnd, start + length);
            }
        }
    }
    size_t addedItems = 0;
    for (const auto& a : added) addedItems += a.items.size();

    const std::vector<LongChunkList> longLists = long_chunk_lists(header);
    const uint8_t* table = header + 0x40;
    auto place_in_copy = [&](uint32_t tableOffset, size_t length, uint64_t onlyColumn, uint32_t& newOffset) {
        const uint8_t* address = table + tableOffset;
        if (address < data) return false;
        size_t offset = size_t(address - data);
        for (uint32_t c : tableColumns) {
            const Column& col = cols[c];
            if (offset < col.offset || offset >= col.offset + size_t(col.count) * col.rowSize ||
                (onlyColumn && col.id != onlyColumn))
                continue;
            size_t inColumn = offset - col.offset;
            if (inColumn % col.rowSize || length > col.rowSize) return false;
            newOffset = static_cast<uint32_t>(col.newOffset + inColumn);
            return true;
        }
        return false;
    };
    for (const auto& entry : longLists) addedItems += entry.items.size();

    size_t at = 0;
    for (uint32_t k = 0; k < inTable; ++k) {
        Column& col = cols[tableColumns[k]];
        col.newOffset = static_cast<uint32_t>(at);
        at = (at + size_t(col.newCount) * col.rowSize + 7) & ~size_t(7);
    }
    for (uint32_t k = 0; k < inTable; ++k) {
        Column& col = cols[tableColumns[k]];
        if (col.listStart == std::numeric_limits<size_t>::max()) continue;
        at = (at + 15) & ~size_t(15);
        col.relocatedListStart = at + (col.listStart % 16);
        at = col.relocatedListStart + col.listEnd - col.listStart;
    }
    size_t addedItemsOffset = (at + 15) & ~size_t(15);
    if (addedItemsOffset + addedItems > 0xFFFFFFFFu) return false;
    size_t listLength = (size_t(total) * inTable * width + 15) & ~size_t(15);
    size_t size = 0x40 + ((columns * 24 + 15) & ~size_t(15)) + listLength + addedItemsOffset + addedItems + 16;
    uint8_t* block = static_cast<uint8_t*>(std::calloc(1, size));
    if (!block) return false;
    uint8_t* newHeader = block;
    uint8_t* newDescriptors = block + 0x40;
    uint8_t* newList = newDescriptors + ((columns * 24 + 15) & ~size_t(15));
    uint8_t* newData = newList + listLength;

    std::memcpy(newHeader, header, 0x40);
    std::memcpy(newHeader + 0x24, &total, 4);
    std::memcpy(newDescriptors, descriptors, columns * 24);
    for (uint32_t k = 0; k < inTable; ++k) {
        Column& col = cols[tableColumns[k]];
        uint8_t* d = newDescriptors + tableColumns[k] * 24;
        std::memcpy(d + 8, &col.newCount, 4);
        std::memcpy(d + 12, &col.newOffset, 4);
        std::memcpy(newData + col.newOffset, data + col.offset, size_t(col.count) * col.rowSize);
        if (col.id != kChunkColumn && !is_auxiliary_list(col.id)) continue;
        if (col.listStart != std::numeric_limits<size_t>::max())
            std::memcpy(newData + col.relocatedListStart, data + col.listStart, col.listEnd - col.listStart);
        for (uint32_t r = 0; r < col.count; ++r) {
            size_t oldOffset = col.offset + size_t(r) * col.rowSize;
            size_t newOffset = col.newOffset + size_t(r) * col.rowSize;
            uint8_t* row = newData + newOffset;
            size_t length = 0;
            list_size(col.id, row, length);
            uint32_t moved = length ? static_cast<uint32_t>(col.relocatedListStart +
                (oldOffset + read_u32(row) - col.listStart) - newOffset) : 0;
            std::memcpy(row, &moved, sizeof(moved));
        }
    }
    for (uint32_t e = 0; e < entries; ++e)
        for (uint32_t k = 0; k < inTable; ++k)
            write_index(newList, e * inTable + k, width, read_index(list, e * inTable + k, width));
    uint8_t* nextItems = newData + addedItemsOffset;
    for (size_t e = 0; e < added.size(); ++e) {
        const Addition& a = added[e];
        for (uint32_t k = 0; k < inTable; ++k) {
            uint32_t r = newRows[e][k];
            write_index(newList, (entries + static_cast<uint32_t>(e)) * inTable + k, width, r);
            Column& col = cols[tableColumns[k]];
            if (r == 0xFFFFFFFF || is_auxiliary_list(col.id)) continue;
            uint8_t* row = newData + col.newOffset + size_t(r) * col.rowSize;
            if (col.id == kChunkColumn) {
                std::memcpy(nextItems, a.items.data(), a.items.size());
                uint32_t offset = static_cast<uint32_t>(nextItems - row);
                uint16_t count = static_cast<uint16_t>(a.items.size() / 8);
                std::memcpy(row, &offset, 4);
                std::memcpy(row + 4, &count, 2);
                row[6] = 8;
                row[7] = a.rowKind;
                nextItems += a.items.size();
                continue;
            }
            for (const auto& [id, bytes] : a.rows)
                if (id == col.id) std::memcpy(row, bytes.data(), bytes.size());
        }
    }
    std::vector<uint32_t> placed;
    for (const auto& entry : longLists) {
        uint32_t recordOffset = 0, rowOffset = 0;
        if (!place_in_copy(entry.recordAt, entry.record.size(), 0, recordOffset) ||
            !place_in_copy(entry.rowAt, 8, kChunkColumn, rowOffset)) {
            log_msg(LOG_WARN, "Redirects: archive %016llX record +0x%X is not a row of its table; left as it is",
                    static_cast<unsigned long long>(group.archive), entry.recordAt);
            continue;
        }
        uint8_t* row = newData + rowOffset;
        uint32_t offset = static_cast<uint32_t>(nextItems - row);
        uint16_t count = static_cast<uint16_t>(entry.items.size() / 8);
        std::memcpy(nextItems, entry.items.data(), entry.items.size());
        std::memcpy(row, &offset, 4);
        std::memcpy(row + 4, &count, 2);
        std::memcpy(newData + recordOffset, entry.record.data(), entry.record.size());
        nextItems += entry.items.size();
        placed.push_back(entry.recordAt);
    }
    {
        std::lock_guard<std::mutex> lock(g_setup_mutex);
        if (*reinterpret_cast<uint8_t**>(packfile + 0x30) != header) {
            std::free(block);
            return false;
        }
        g_setup_extensions.push_back({newHeader, entries, atSetup, group.namedLookup});
        *reinterpret_cast<uint8_t**>(packfile + 0x58) = newData;
        *reinterpret_cast<uint8_t**>(packfile + 0x50) = newList;
        *reinterpret_cast<uint8_t**>(packfile + 0x48) = newDescriptors;
        std::atomic_thread_fence(std::memory_order_seq_cst);
        *reinterpret_cast<uint8_t**>(packfile + 0x30) = newHeader;
    }
    first = entries;
    for (uint32_t recordAt : placed) long_chunk_list_placed(group.archive, recordAt);
    return true;
}

bool extend_for_redirects(uint8_t* packfile, uint64_t archive) {
    if (long_chunk_lists(*reinterpret_cast<uint8_t**>(packfile + 0x30)).empty()) return true;
    ArchiveAdditions none;
    none.archive = archive;
    uint32_t first = 0;
    return extend_table(packfile, none, true, first);
}

void extend_at_setup(uint8_t* packfile) {
    if (!packfile) return;
    uint8_t* header = *reinterpret_cast<uint8_t**>(packfile + 0x30);
    if (!header || *reinterpret_cast<uint32_t*>(header) != 0x52504639) return;
    uint64_t archive = *reinterpret_cast<uint64_t*>(header + 0x10);
    {
        std::lock_guard<std::mutex> lock(g_setup_mutex);
        for (const auto& x : g_setup_extensions)
            if (x.header == header) return;
    }
    if (*reinterpret_cast<uint8_t**>(packfile + 0x48) == header) return;
    for (auto& group : g_additions) {
        if (group.archive != archive) continue;
        uint32_t first = 0;
        bool extended = extend_table(packfile, group, true, first);
        if (!extended) {
            uint8_t* h = *reinterpret_cast<uint8_t**>(packfile + 0x30);
            log_msg(LOG_WARN, "Additions: archive %016llX: its table could not be extended at setup (columns %u, elsewhere %u, entries %u, width %u)",
                    static_cast<unsigned long long>(archive), h ? *reinterpret_cast<uint16_t*>(h + 0x20) : 0,
                    h ? *reinterpret_cast<uint16_t*>(h + 0x22) : 0, h ? *reinterpret_cast<uint32_t*>(h + 0x24) : 0,
                    h ? h[0x2C] : 0);
            return;
        }
        log_msg(LOG_INFO, "Additions: archive %016llX: %zu entries added at setup (from entry %u)",
                static_cast<unsigned long long>(archive), group.entries.size(), first);
        return;
    }
    if (!extend_for_redirects(packfile, archive))
        log_msg(LOG_WARN, "Redirects: archive %016llX: its table could not be copied with room for its chunk lists",
                static_cast<unsigned long long>(archive));
}

// ---------------------------------------------------------------------------
// The title functions hooked before boot

constexpr size_t kSetupRva = 0x0087AEC0;
constexpr uint8_t kSetupSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x4D, 0x85, 0xC0, 0x74, 0x25, 0x89, 0x11,
                                 0x4C, 0x89, 0xC2, 0x4C, 0x89, 0xCE, 0x48, 0x89, 0xCF};
constexpr size_t kMountedRva = 0x028CE230;
constexpr uint8_t kMountedSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x02, 0x48, 0x89,
                                   0xCE, 0x48, 0x89, 0xD7, 0x48, 0x89, 0xD1, 0x66, 0xBA, 0x03, 0x00};
constexpr size_t kSetupReturnRvas[] = {0x00FC2680, 0x00FA87FE};
constexpr size_t kRegisterRva = 0x0258E220;
constexpr uint8_t kRegisterSig[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56,
                                    0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x48, 0x49, 0x89, 0xCE};
constexpr size_t kCollectionsRva = 0x098D4B30;
constexpr size_t kEngineRva = 0x0ABCC598;
constexpr size_t kSizeOfRva = 0x050CEF40;

bool matches_bytes(uintptr_t address, const uint8_t* expected, size_t len) {
    if (!g_host || !g_host->memory.read) return false;
    std::vector<uint8_t> actual(len);
    if (!g_host->memory.read(address, actual.data(), len)) return false;
    return std::memcmp(actual.data(), expected, len) == 0;
}

thread_local uintptr_t tl_setup_cols = 0;
thread_local uintptr_t tl_setup_header = 0;
thread_local uintptr_t tl_setup_ret = 0;
thread_local uintptr_t tl_mounted_object = 0;

void setup_before(uintptr_t, pengvin_regs_t* regs) {
    tl_setup_cols = static_cast<uintptr_t>(regs->rcx);
    tl_setup_header = static_cast<uintptr_t>(regs->r8);
    tl_setup_ret = static_cast<uintptr_t>(regs->ret);
}

void setup_after(uintptr_t, pengvin_regs_t*) {
    if (!g_base) return;
    uint8_t* header = reinterpret_cast<uint8_t*>(tl_setup_header);
    if (header && g_host && g_host->memory.is_readable(reinterpret_cast<uintptr_t>(header), 4)) {
        uint32_t magic = 0;
        g_host->memory.read(reinterpret_cast<uintptr_t>(header), reinterpret_cast<uint8_t*>(&magic), 4);
        if (magic == 0x52504639) {
            apply_redirects(header);
            for (size_t rva : kSetupReturnRvas)
                if (tl_setup_ret == reinterpret_cast<uintptr_t>(g_base) + rva) {
                    extend_at_setup(reinterpret_cast<uint8_t*>(tl_setup_cols - 0x28));
                    break;
                }
        }
    }
}

void mounted_before(uintptr_t, pengvin_regs_t* regs) {
    tl_mounted_object = static_cast<uintptr_t>(regs->rdx);
}

void mounted_after(uintptr_t, pengvin_regs_t*) {
    if (tl_mounted_object) extend_at_setup(reinterpret_cast<uint8_t*>(tl_mounted_object));
}

// Pool size lookup hook: PengVIn replaces the title's generic
// pool-size function at this RVA before mods load, so we detour its entry at
// runtime and extend the returned size for our added resource kind.
using PoolSizeFn = uint32_t (__attribute__((ms_abi)) *)(const void*, uint32_t, uint32_t, uint32_t);
std::atomic<PoolSizeFn> g_pool_size_original{nullptr};

uint32_t __attribute__((ms_abi)) pool_size_detour(const void* table, uint32_t buckets, uint32_t hash, uint32_t otherwise) {
    PoolSizeFn original = g_pool_size_original.load(std::memory_order_acquire);
    uint32_t value = original ? original(table, buckets, hash, otherwise) : otherwise;
    for (auto& store : g_stores) {
        if (store.hash != hash || store.added == 0) continue;
        value += store.added;
        if (store.told.exchange(1) == 0)
            log_msg(LOG_INFO, "Stores: %s gets %u places instead of %u, for the added files",
                    store.name, value, value - store.added);
        break;
    }
    return value;
}

// ---------------------------------------------------------------------------
// Additions worker (mounts and registers new archive entries)

void read_packfiles(const std::unordered_set<uint64_t>& wanted,
                    std::unordered_map<uint64_t, std::pair<uint8_t*, uint16_t>>& found) {
    found.clear();
    uint8_t* collections = *reinterpret_cast<uint8_t**>(g_base + kCollectionsRva);
    if (!collections || !readable_object(collections, 0x28)) return;
    for (int part = 0; part < 2; ++part) {
        uint32_t count = *reinterpret_cast<uint32_t*>(collections + 0x08 + part * 0x10);
        uint8_t*** array_ptr = reinterpret_cast<uint8_t***>(collections + 0x10 + part * 0x10);
        uint8_t** array = *array_ptr;
        if (!array || count > 0x10000 || !readable_object(reinterpret_cast<uint8_t*>(array), size_t(count) * sizeof(void*)))
            continue;
        for (uint32_t i = 0; i < count; ++i) {
            uint8_t* object = array[i];
            if (!object || !readable_object(object, 0x60)) continue;
            uint8_t* packfile = *reinterpret_cast<uint8_t**>(object + 0x58);
            if (!packfile || !readable_object(packfile, 0x38)) continue;
            uint8_t* header = *reinterpret_cast<uint8_t**>(packfile + 0x30);
            if (!header || !readable_object(header, 0x18) || *reinterpret_cast<uint32_t*>(header) != 0x52504639)
                continue;
            uint64_t archive = *reinterpret_cast<uint64_t*>(header + 0x10);
            if (wanted.count(archive) && !found.count(archive))
                found[archive] = {packfile, static_cast<uint16_t>(part ? i + 1000 : i)};
        }
    }
}

void read_registered_archives(std::unordered_set<uint16_t>& registered) {
    registered.clear();
    uint8_t* engine = g_base + kEngineRva;
    if (!readable_object(engine, 0x30)) return;
    uint32_t* handles = *reinterpret_cast<uint32_t**>(engine);
    uint32_t count = *reinterpret_cast<uint32_t*>(engine + 0x28);
    if (!handles || count == 0 || count > 0x4000000 ||
        !readable_object(reinterpret_cast<uint8_t*>(handles), size_t(count) * sizeof(uint32_t)))
        return;
    for (uint32_t i = 0; i < count; ++i)
        registered.insert(static_cast<uint16_t>(handles[i] >> 16));
}

void handles_of(uint16_t index, std::unordered_set<uint32_t>& handles) {
    handles.clear();
    uint8_t* engine = g_base + kEngineRva;
    if (!readable_object(engine, 0x30)) return;
    uint32_t* all = *reinterpret_cast<uint32_t**>(engine);
    uint32_t count = *reinterpret_cast<uint32_t*>(engine + 0x28);
    if (!all || count == 0 || count > 0x4000000 ||
        !readable_object(reinterpret_cast<uint8_t*>(all), size_t(count) * sizeof(uint32_t)))
        return;
    for (uint32_t i = 0; i < count; ++i)
        if ((all[i] >> 16) == index) handles.insert(all[i]);
}

uint32_t call_register(uint32_t handle) {
    uint32_t streaming = 0xFFFFFFFF;
    uint64_t args[2] = {reinterpret_cast<uint64_t>(&streaming), handle};
    uint64_t rax = 0;
    uint32_t signal = 0;
    if (!g_host->memory.call_win64(reinterpret_cast<uintptr_t>(g_base) + kRegisterRva, args, 2, &rax, &signal))
        return 0xFFFFFFFE;
    return streaming;
}

void additions_worker() {
    // Wait for the title image to be ready (it already is when the mod is loaded).
    if (!matches_bytes(reinterpret_cast<uintptr_t>(g_base) + kRegisterRva, kRegisterSig, sizeof(kRegisterSig))) {
        log_msg(LOG_ERROR, "Additions: register function does not match this game build; new entries are not added");
        return;
    }
    size_t left = g_additions.size();
    if (left == 0) return;
    std::unordered_set<uint64_t> wanted;
    std::unordered_map<uint64_t, std::pair<uint8_t*, uint16_t>> mounted;
    std::unordered_set<uint16_t> registered;
    std::unordered_set<uint32_t> of_archive;
    for (int tick = 0; tick < 1200 && left > 0 && !g_stopping.load(std::memory_order_acquire); ++tick) {
        wanted.clear();
        for (const auto& group : g_additions)
            if (!group.done) wanted.insert(group.archive);
        if (!wanted.empty()) read_packfiles(wanted, mounted);
        read_registered_archives(registered);
        for (auto& group : g_additions) {
            if (group.done) continue;
            auto found = mounted.find(group.archive);
            if (found == mounted.end()) continue;
            uint8_t* packfile = found->second.first;
            uint16_t index = found->second.second;
            uint32_t first = 0;
            bool at_setup = extended_at_setup(packfile, first);
            bool resources = false;
            for (const auto& entry : group.entries)
                if (entry.rowKind == 2) { resources = true; break; }
            if (resources && !registered.count(index)) {
                if (tick % 20 == 0)
                    log_msg(LOG_INFO, "Additions: archive %016llX mounted (index %u), its entries not registered yet",
                            static_cast<unsigned long long>(group.archive), index);
                continue;
            }
            if (resources) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2000));
                at_setup = extended_at_setup(packfile, first);
            }
            bool extended = false;
            if (at_setup) {
                extended = true;
            } else if (g_at_mount.load(std::memory_order_acquire)) {
                continue;
            } else {
                extended = extend_table(packfile, group, false, first);
            }
            group.done = true;
            --left;
            if (!extended) {
                log_msg(LOG_WARN, "Additions: archive %016llX: its table could not be extended",
                        static_cast<unsigned long long>(group.archive));
                continue;
            }
            handles_of(index, of_archive);
            for (size_t e = 0; e < group.entries.size(); ++e) {
                if (group.entries[e].rowKind != 2) continue;
                uint32_t handle = (uint32_t(index) << 16) | (first + static_cast<uint32_t>(e));
                if (at_setup && of_archive.count(handle)) continue;
                call_register(handle);
            }
        }
        if (left > 0) std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    if (left > 0 && g_stopping.load(std::memory_order_acquire))
        log_msg(LOG_INFO, "Additions: stopped before %zu archive(s) mounted", left);
    else if (left > 0)
        log_msg(LOG_WARN, "Additions: %zu archive(s) were never mounted; their new entries are missing", left);
    else
        log_msg(LOG_INFO, "Additions: all archive additions applied");
}

// ---------------------------------------------------------------------------
// E60 engine audio swap (audio.rpf read substitution)

constexpr uint64_t kE60Offset = 0x28a790;
constexpr uint64_t kE60Size = 0x2330;
constexpr uint64_t kE60PlainSize = 65536;
constexpr uint64_t kAudioRpfSize = 28543454672ULL;
constexpr uint8_t kE60OrigSha[32] = {0xb6, 0x94, 0xb2, 0x35, 0xa3, 0x46, 0x33, 0x11, 0x71, 0xd2, 0x17, 0x1b,
                                    0xb3, 0xef, 0xf6, 0x5c, 0xad, 0x70, 0x29, 0xc4, 0x12, 0x9b, 0x85, 0x4b,
                                    0xf6, 0xce, 0x26, 0xac, 0x4f, 0x09, 0x1d, 0xaa};
constexpr uint8_t kE60NewSha[32] = {0x27, 0x14, 0x86, 0x02, 0x7b, 0xab, 0x2f, 0x2b, 0xcf, 0x12, 0xb8, 0x9e,
                                   0x2a, 0x94, 0xb7, 0x8e, 0x1b, 0x9a, 0x50, 0xf2, 0x64, 0x3b, 0x33, 0x36,
                                   0x72, 0xb0, 0x1f, 0x84, 0xae, 0x6c, 0x8d, 0x48};
std::vector<uint8_t> g_e60_raw;
std::vector<uint8_t> g_e60_plain;
bool g_e60_enabled = false;
std::atomic<uint32_t> g_e60_reads{0};

bool sha256_region(const fs::path& path, uint64_t offset, uint64_t length, const uint8_t expected[32]) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    file.seekg(static_cast<std::streamoff>(offset));
    if (!file) return false;
    Sha256 sha;
    sha.init();
    std::vector<uint8_t> buffer(64 * 1024);
    uint64_t left = length;
    while (left > 0) {
        size_t want = static_cast<size_t>(std::min<uint64_t>(left, buffer.size()));
        file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(want));
        if (file.gcount() != static_cast<std::streamsize>(want)) return false;
        sha.update(buffer.data(), want);
        left -= want;
    }
    uint8_t digest[32];
    sha.final(digest);
    return std::memcmp(digest, expected, 32) == 0;
}

bool sha256_bytes(const std::vector<uint8_t>& bytes, const uint8_t expected[32]) {
    Sha256 sha;
    sha.init();
    sha.update(bytes.data(), bytes.size());
    uint8_t digest[32];
    sha.final(digest);
    return std::memcmp(digest, expected, 32) == 0;
}

void init_e60() {
    fs::path e60_path = fs::path(g_mod_dir) / "e60.engine";
    std::error_code ec;
    if (!fs::is_regular_file(e60_path, ec)) {
        log_msg(LOG_WARN, "E60 audio swap: e60.engine not found in the mod folder; skipping");
        return;
    }
    uint64_t e60_file_size = fs::file_size(e60_path, ec);
    if (ec || e60_file_size != kE60Size) {
        log_msg(LOG_WARN, "E60 audio swap: e60.engine has an unexpected size; skipping");
        return;
    }
    if (!g_title_dir.empty()) {
        fs::path audio_path = fs::path(g_title_dir) / "audio.rpf";
        uint64_t audio_size = fs::file_size(audio_path, ec);
        if (ec || audio_size != kAudioRpfSize) {
            log_msg(LOG_WARN, "E60 audio swap: audio.rpf is not the expected 1.0.2.1 archive; skipping");
            return;
        }
        if (!sha256_region(audio_path, kE60Offset, kE60Size, kE60OrigSha)) {
            log_msg(LOG_WARN, "E60 audio swap: audio.rpf block does not match the expected sound; skipping");
            return;
        }
    } else {
        log_msg(LOG_WARN, "E60 audio swap: title folder is unavailable; skipping");
        return;
    }
    std::ifstream file(e60_path, std::ios::binary);
    std::vector<uint8_t> raw(kE60Size);
    file.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
    if (!file || !sha256_bytes(raw, kE60NewSha)) {
        log_msg(LOG_WARN, "E60 audio swap: e60.engine checksum mismatch; skipping");
        return;
    }
    std::vector<uint8_t> plain(kE60PlainSize);
    uLongf dest_len = static_cast<uLongf>(plain.size());
    if (uncompress(plain.data(), &dest_len, raw.data(), static_cast<uLong>(raw.size())) != Z_OK ||
        dest_len != kE60PlainSize) {
        log_msg(LOG_WARN, "E60 audio swap: e60.engine could not be inflated; skipping");
        return;
    }
    g_e60_raw = std::move(raw);
    g_e60_plain = std::move(plain);
    g_e60_enabled = true;
    log_msg(LOG_INFO, "E60 engine audio loaded (Schafter V12 -> Tempesta)");
}

constexpr uint64_t kAudioToken = 3;
constexpr uint64_t kE60Cookie = 0xE60;

bool path_ends_with_audio_rpf(const uint8_t* path, size_t len) {
    std::string text(reinterpret_cast<const char*>(path), len);
    for (char& c : text)
        if (c == '\\') c = '/';
    std::string lower;
    lower.reserve(text.size());
    for (char c : text) lower.push_back(c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c);
    return lower == "audio.rpf" || (lower.size() > 9 && lower.compare(lower.size() - 10, 10, "/audio.rpf") == 0);
}

uint64_t watcher_open(uintptr_t, const uint8_t* path, size_t path_len, uint64_t file_len) {
    if (!g_e60_enabled || !path) return 0;
    if (file_len != kAudioRpfSize) return 0;
    return path_ends_with_audio_rpf(path, path_len) ? kAudioToken : 0;
}

void watcher_close(uintptr_t, uint64_t) {}

pengvin_read_plan_t watcher_before(uintptr_t, uint64_t token, const pengvin_read_info_t* read) {
    pengvin_read_plan_t plan{PENGVIN_PLAN_AS_USUAL, 0, 0};
    if (!g_e60_enabled || token != kAudioToken || !read) return plan;
    if (read->compression != 0) {
        bool zlib_stream = (read->compression & 1u) != 0;
        if (zlib_stream && read->offset == kE60Offset && read->source_size == kE60Size &&
            read->destination_size == kE60PlainSize) {
            plan.kind = PENGVIN_PLAN_SKIP;
            plan.cookie = kE60Cookie;
        }
    }
    return plan;
}

int64_t watcher_after(uintptr_t, uint64_t token, const pengvin_read_info_t* read,
                      uint8_t* out, size_t out_len, size_t filled, uint64_t cookie) {
    if (!g_e60_enabled || token != kAudioToken || !read || !out) return static_cast<int64_t>(filled);
    if (cookie == kE60Cookie) {
        if (out_len < g_e60_plain.size()) return -1;
        std::memcpy(out, g_e60_plain.data(), g_e60_plain.size());
        if (out_len > g_e60_plain.size()) std::memset(out + g_e60_plain.size(), 0, out_len - g_e60_plain.size());
        if (g_e60_reads.fetch_add(1) <= 48)
            log_msg(LOG_INFO, "E60 audio read #%u offset=%lld bytes=%lld",
                    g_e60_reads.load(), static_cast<long long>(read->offset), static_cast<long long>(out_len));
        return static_cast<int64_t>(out_len);
    }
    if (read->compression != 0) return static_cast<int64_t>(filled);
    uint64_t start = read->offset;
    uint64_t end = start + std::min<uint64_t>(out_len, read->source_size ? read->source_size : out_len);
    uint64_t lo = std::max(start, kE60Offset);
    uint64_t hi = std::min(end, kE60Offset + kE60Size);
    if (lo < hi) {
        std::memcpy(out + (lo - start), g_e60_raw.data() + (lo - kE60Offset), static_cast<size_t>(hi - lo));
        if (g_e60_reads.fetch_add(1) <= 48)
            log_msg(LOG_INFO, "E60 audio read #%u offset=%lld bytes=%lld",
                    g_e60_reads.load(), static_cast<long long>(read->offset), static_cast<long long>(out_len));
    }
    return static_cast<int64_t>(filled);
}

// ---------------------------------------------------------------------------
// Mod entry

void on_shutdown(uintptr_t) {
    g_stopping.store(true, std::memory_order_release);
    if (g_worker.joinable()) g_worker.join();
    if (g_host) {
        if (g_watcher_handle) {
            g_host->world.unwatch_files(g_host->world.ctx, g_watcher_handle);
            g_watcher_handle = 0;
        }
        if (g_overlay_levels) g_host->files.remove(g_host->files.ctx, g_overlay_levels);
        if (g_overlay_packs) g_host->files.remove(g_host->files.ctx, g_overlay_packs);
        g_overlay_levels = g_overlay_packs = 0;
        log_msg(LOG_INFO, "real-vehicles-pack shut down");
    }
}

}  // namespace

extern "C" __attribute__((visibility("default")))
bool pengvin_mod_entry(const pengvin_host_api_t* host, pengvin_mod_callbacks_t* callbacks) {
    if (!host || !callbacks || host->abi_version != PENGVIN_MOD_ABI_VERSION) return false;
    if (host->size < offsetof(pengvin_host_api_t, files) + sizeof(pengvin_files_api_t)) {
        return false;
    }
    g_host = host;
    g_base = reinterpret_cast<uint8_t*>(host->title_base);
    g_mod_dir = utf8_string(host->mod_dir);
    g_title_dir = utf8_string(host->title_dir);

    log_msg(LOG_INFO, "real-vehicles-pack initializing (mod_dir=%s, title=%s)",
            g_mod_dir.c_str(), g_title_dir.c_str());

    if (g_mod_dir.empty()) {
        log_msg(LOG_ERROR, "mod folder is unknown");
        return false;
    }
    if (!load_manifest()) return false;
    if (g_named_lookup) {
        log_msg(LOG_WARN, "named lookup packs are not supported by this port; %zu archive group(s) may not be found",
                g_additions.size());
    }

    // Show the prepared archive overlays in the title's folder.
    pengvin_utf8_t title_levels = pengvin_utf8_t{reinterpret_cast<const uint8_t*>("levels.rpf"), 10};
    pengvin_utf8_t source_levels = pengvin_utf8_t{reinterpret_cast<const uint8_t*>("overlay/levels.rpf"), 18};
    pengvin_utf8_t title_packs = pengvin_utf8_t{reinterpret_cast<const uint8_t*>("packs.rpf"), 9};
    pengvin_utf8_t source_packs = pengvin_utf8_t{reinterpret_cast<const uint8_t*>("overlay/packs.rpf"), 17};
    g_overlay_levels = host->files.overlay(host->files.ctx, title_levels, source_levels);
    g_overlay_packs = host->files.overlay(host->files.ctx, title_packs, source_packs);
    if (!g_overlay_levels || !g_overlay_packs) {
        log_msg(LOG_ERROR, "could not show the archive overlay (missing overlay/levels.rpf or overlay/packs.rpf?)");
        return false;
    }

    // Hook the archive table setup/mount to apply redirects and additions.
    uintptr_t title = host->title_base;
    if (!matches_bytes(title + kSetupRva, kSetupSig, sizeof(kSetupSig)) ||
        !matches_bytes(title + kMountedRva, kMountedSig, sizeof(kMountedSig))) {
        log_msg(LOG_ERROR, "the title's archive functions do not match this game build");
        return false;
    }
    bool setup_ok = host->hooks.stage_entry(host->hooks.ctx, title + kSetupRva, kSetupSig, sizeof(kSetupSig),
                                            setup_before, setup_after, 0, nullptr);
    bool mount_ok = host->hooks.stage_entry(host->hooks.ctx, title + kMountedRva, kMountedSig, sizeof(kMountedSig),
                                            mounted_before, mounted_after, 0, nullptr);
    if (!setup_ok || !mount_ok) {
        log_msg(LOG_ERROR, "could not stage archive hooks (setup=%d mount=%d)", setup_ok ? 1 : 0, mount_ok ? 1 : 0);
        return false;
    }
    if (mount_ok) g_at_mount.store(true, std::memory_order_release);

    // Store sizes: count files of each resource kind added by the manifest.
    for (auto& store : g_stores) {
        store.hash = joaat(store.name);
        store.added = 0;
        for (const auto& group : g_additions)
            for (const auto& addition : group.entries) {
                const auto* record = row_of(addition, kResourceColumn);
                if (record && record->size() == 20) {
                    uint32_t kind = read_u32(record->data() + 16);
                    if (kind == store.kind) ++store.added;
                }
            }
    }
    bool need_store = false;
    for (const auto& store : g_stores)
        if (store.added) need_store = true;
    if (need_store) {
        uintptr_t trampoline = 0;
        if (host->hooks.install_detour == nullptr ||
            !host->hooks.install_detour(host->hooks.ctx, title + kSizeOfRva, nullptr, 0,
                                        reinterpret_cast<uintptr_t>(&pool_size_detour), &trampoline) ||
            trampoline == 0) {
            log_msg(LOG_ERROR, "could not hook the title's pool size lookup");
            return false;
        }
        g_pool_size_original.store(reinterpret_cast<PoolSizeFn>(trampoline), std::memory_order_release);
    }

    // E60 engine audio swap, served through a file watcher on audio.rpf.
    init_e60();
    if (g_e60_enabled) {
        g_watcher.size = sizeof(pengvin_file_watcher_t);
        g_watcher.on_open = watcher_open;
        g_watcher.on_close = watcher_close;
        g_watcher.before_read = watcher_before;
        g_watcher.after_read = watcher_after;
        g_watcher.on_object = nullptr;
        g_watcher_handle = host->world.watch_files(host->world.ctx, &g_watcher, 0);
        if (!g_watcher_handle)
            log_msg(LOG_WARN, "E60 audio swap: file watcher could not be registered");
    }

    if (!g_additions.empty() && matches_bytes(title + kRegisterRva, kRegisterSig, sizeof(kRegisterSig))) {
        g_stopping.store(false, std::memory_order_release);
        try {
            g_worker = std::thread(additions_worker);
        } catch (...) {
            log_msg(LOG_WARN, "could not start the additions worker thread");
        }
    }

    callbacks->shutdown = on_shutdown;
    log_msg(LOG_INFO, "real-vehicles-pack ready: %zu redirect(s), %zu addition archive(s), E60 %s",
            g_redirects.size(), g_additions.size(), g_e60_enabled ? "on" : "off");
    return true;
}
