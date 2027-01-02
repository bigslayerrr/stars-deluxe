#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <span>
#include <string>
#include <unistd.h>
#include <vector>

#include "savestate_atomic.h"

namespace fs = std::filesystem;
using namespace Core;

struct MockFS {
    std::map<std::string, std::vector<uint8_t>> files;
    bool fail_open = false;
    bool fail_write_midway = false;
    bool fail_rename = false;
    int fail_rename_on_call = 0; // 0 = never, 1 = first rename, 2 = second rename
    int rename_calls = 0;
    bool crash_after_rename_1 = false;
    bool short_size_after_write = false;
    bool atomic_replace = true;

    // Optional hook invoked right before each rename call (1-based call index).
    std::function<void(int rename_index)> on_before_rename;

    SaveStateFileOps ops() {
        SaveStateFileOps o{};
        o.atomic_replace = atomic_replace;
        o.write_flush_close = [this](const std::string& p, std::span<const uint8_t> h,
                                     std::span<const uint8_t> body) {
            if (fail_open) {
                return SaveStateFileOps::WriteOutcome::OpenFailed;
            }
            if (fail_write_midway) {
                files[p] = {h.begin(), h.begin() + std::min<size_t>(h.size(), 4)};
                return SaveStateFileOps::WriteOutcome::WriteFailed;
            }
            std::vector<uint8_t> data;
            data.reserve(h.size() + body.size());
            data.insert(data.end(), h.begin(), h.end());
            data.insert(data.end(), body.begin(), body.end());
            if (short_size_after_write && !data.empty()) {
                data.pop_back();
            }
            files[p] = std::move(data);
            return SaveStateFileOps::WriteOutcome::Ok;
        };
        o.exists = [this](const std::string& p) { return files.find(p) != files.end(); };
        o.get_size = [this](const std::string& p) -> uint64_t {
            auto it = files.find(p);
            return it == files.end() ? 0 : static_cast<uint64_t>(it->second.size());
        };
        o.rename = [this](const std::string& src, const std::string& dst) {
            ++rename_calls;
            if (on_before_rename) {
                on_before_rename(rename_calls);
            }
            if (fail_rename || (fail_rename_on_call > 0 && rename_calls == fail_rename_on_call)) {
                return false;
            }
            auto it = files.find(src);
            if (it == files.end()) {
                return false;
            }
            if (!atomic_replace && files.find(dst) != files.end()) {
                return false; // Android SAF Rename fails if dst exists
            }
            auto data = std::move(it->second);
            files.erase(it);
            files[dst] = std::move(data);
            if (crash_after_rename_1 && rename_calls == 1) {
                throw std::runtime_error("simulated power loss after rename 1");
            }
            return true;
        };
        o.remove = [this](const std::string& p) { return files.erase(p) > 0; };
        return o;
    }
};

static std::vector<uint8_t> bytes(const std::string& s) {
    return {s.begin(), s.end()};
}

int main() {
    const std::string slot = "/states/00040000001B5000.01.cst";
    const auto old_hdr = bytes("OLD_HDR_");
    const auto old_body = bytes("OLD_SAVE_PAYLOAD_12345");
    const auto old_full = bytes("OLD_HDR_OLD_SAVE_PAYLOAD_12345");
    const auto new_hdr = bytes("NEW_HDR_");
    const auto new_body = bytes("NEW_SAVE_PAYLOAD_ABCDE");
    const auto new_full = bytes("NEW_HDR_NEW_SAVE_PAYLOAD_ABCDE");

    // 1. Normal atomic replace overwrites old save cleanly, no .tmp/.prev left.
    {
        MockFS m;
        m.files[slot] = old_full;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::Ok);
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
    }

    // 2. Crash / write failure mid-write: old save untouched, .tmp cleaned up.
    {
        MockFS m;
        m.files[slot] = old_full;
        m.fail_write_midway = true;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::WriteFailed);
        assert(m.files[slot] == old_full);
        assert(m.files.find(GetSaveStateTempPath(slot)) == m.files.end());
    }

    // 3. Truncated write (size mismatch): old save untouched, .tmp cleaned up.
    {
        MockFS m;
        m.files[slot] = old_full;
        m.short_size_after_write = true;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::WriteFailed);
        assert(m.files[slot] == old_full);
        assert(m.files.find(GetSaveStateTempPath(slot)) == m.files.end());
    }

    // 4. Atomic rename failure: old save untouched, .tmp cleaned up.
    {
        MockFS m;
        m.files[slot] = old_full;
        m.fail_rename = true;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::WriteFailed);
        assert(m.files[slot] == old_full);
        assert(m.files.find(GetSaveStateTempPath(slot)) == m.files.end());
    }

    // 5. Open failure on .tmp: returns OpenFailed, old save untouched.
    {
        MockFS m;
        m.files[slot] = old_full;
        m.fail_open = true;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::OpenFailed);
        assert(m.files[slot] == old_full);
    }

    // 6. First-ever save into empty slot (atomic mode).
    {
        MockFS m;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::Ok);
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
    }

    // 7. Android SAF (non-atomic rename): normal replace succeeds with 2 renames and deletes .prev.
    {
        MockFS m;
        m.atomic_replace = false;
        m.files[slot] = old_full;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::Ok);
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
    }

    // 8. Android SAF: second rename fails -> .prev is rolled back to slot, old save preserved.
    {
        MockFS m;
        m.atomic_replace = false;
        m.files[slot] = old_full;
        m.fail_rename_on_call = 2;
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(res == SaveStateAtomicResult::WriteFailed);
        assert(m.files[slot] == old_full);
        assert(m.files.find(GetSaveStateBackupPath(slot)) == m.files.end());
        assert(m.files.find(GetSaveStateTempPath(slot)) == m.files.end());
    }

    // 9. Android SAF: simulated power cut right after rename 1 (slot -> .prev, .tmp intact).
    //    Read-only listing sees .prev; next LoadState/SaveState recovery restores .prev -> slot.
    {
        MockFS m;
        m.atomic_replace = false;
        m.files[slot] = old_full;
        m.crash_after_rename_1 = true;
        bool threw = false;
        try {
            WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        } catch (const std::runtime_error&) {
            threw = true;
        }
        assert(threw);
        assert(m.files.find(slot) == m.files.end());
        assert(m.files[GetSaveStateBackupPath(slot)] == old_full);

        // Read-only listing sees .prev without mutating anything.
        m.crash_after_rename_1 = false;
        const std::string read_path = ResolveSaveStateReadPath(slot, m.ops());
        assert(read_path == GetSaveStateBackupPath(slot));
        assert(m.files[read_path] == old_full);

        // Recovery on LoadState/SaveState restores .prev -> slot and deletes .tmp.
        RecoverSaveStateFile(slot, m.ops());
        assert(m.files[slot] == old_full);
        assert(m.files.size() == 1);
    }

    // 10. Leftover .tmp with valid target: recovery removes .tmp, keeps target.
    {
        MockFS m;
        m.files[slot] = old_full;
        m.files[GetSaveStateTempPath(slot)] = bytes("PARTIAL_JUNK");
        RecoverSaveStateFile(slot, m.ops());
        assert(m.files[slot] == old_full);
        assert(m.files.size() == 1);
    }

    // 11. Leftover .tmp alone (no target, no .prev): listing ignores .tmp; recovery removes .tmp.
    {
        MockFS m;
        m.files[GetSaveStateTempPath(slot)] = bytes("PARTIAL_JUNK");
        assert(ResolveSaveStateReadPath(slot, m.ops()).empty());
        RecoverSaveStateFile(slot, m.ops());
        assert(m.files.empty());
    }

    // 12. Leftover .prev alongside valid target: recovery deletes .prev, keeps target.
    {
        MockFS m;
        m.files[slot] = new_full;
        m.files[GetSaveStateBackupPath(slot)] = old_full;
        RecoverSaveStateFile(slot, m.ops());
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
    }

    // 13. CONCURRENCY (atomic mode): UI thread lists/inspects slot right before rename.
    //     Listing must NOT delete .tmp, must see valid old save, and save must succeed with new save.
    {
        MockFS m;
        m.atomic_replace = true;
        m.files[slot] = old_full;
        bool saw_before_rename = false;
        m.on_before_rename = [&](int rename_idx) {
            assert(rename_idx == 1);
            saw_before_rename = true;
            // .tmp exists right now; UI thread opens pause menu and resolves read path.
            assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
            const std::string rp = ResolveSaveStateReadPath(slot, m.ops());
            assert(rp == slot);
            assert(m.files[rp] == old_full);
            // .tmp must still be intact!
            assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
        };
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(saw_before_rename);
        assert(res == SaveStateAtomicResult::Ok);
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
        assert(ResolveSaveStateReadPath(slot, m.ops()) == slot);
    }

    // 14. CONCURRENCY (Android SAF mode): UI thread lists/inspects slot right before rename 1
    //     AND right before rename 2. Save must succeed with new save, and slot must remain visible
    //     to listing at both points (target before rename 1, .prev before rename 2).
    {
        MockFS m;
        m.atomic_replace = false;
        m.files[slot] = old_full;
        bool saw_before_r1 = false;
        bool saw_before_r2 = false;
        m.on_before_rename = [&](int rename_idx) {
            if (rename_idx == 1) {
                saw_before_r1 = true;
                // Before rename 1: target holds old save, .tmp holds new save.
                assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
                const std::string rp = ResolveSaveStateReadPath(slot, m.ops());
                assert(rp == slot);
                assert(m.files[rp] == old_full);
                assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
            } else if (rename_idx == 2) {
                saw_before_r2 = true;
                // Before rename 2: target was moved to .prev, .tmp holds new save.
                assert(m.files.find(slot) == m.files.end());
                assert(m.files.find(GetSaveStateBackupPath(slot)) != m.files.end());
                assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
                const std::string rp = ResolveSaveStateReadPath(slot, m.ops());
                assert(rp == GetSaveStateBackupPath(slot));
                assert(m.files[rp] == old_full);
                // Neither .tmp nor .prev was deleted or renamed!
                assert(m.files.find(GetSaveStateTempPath(slot)) != m.files.end());
                assert(m.files.find(GetSaveStateBackupPath(slot)) != m.files.end());
            }
        };
        auto res = WriteSaveStateAtomic(slot, new_hdr, new_body, m.ops());
        assert(saw_before_r1 && saw_before_r2);
        assert(res == SaveStateAtomicResult::Ok);
        assert(m.files[slot] == new_full);
        assert(m.files.size() == 1);
        assert(ResolveSaveStateReadPath(slot, m.ops()) == slot);
    }

    // 15. Real filesystem test with fflush() + ::fsync(fileno(fp)) + concurrent listing check.
    {
        const fs::path dir = fs::temp_directory_path() / "stars_savestate_atomic_test";
        fs::remove_all(dir);
        fs::create_directories(dir);
        const std::string real_slot = (dir / "00040000001B5000.01.cst").string();

        {
            std::ofstream ofs(real_slot, std::ios::binary);
            ofs.write(reinterpret_cast<const char*>(old_full.data()), old_full.size());
        }

        bool fsync_called = false;
        SaveStateFileOps real_ops{};
        real_ops.atomic_replace = true;
        real_ops.write_flush_close = [&](const std::string& p, std::span<const uint8_t> h,
                                         std::span<const uint8_t> b) {
            FILE* fp = std::fopen(p.c_str(), "wb");
            if (!fp) {
                return SaveStateFileOps::WriteOutcome::OpenFailed;
            }
            if (std::fwrite(h.data(), 1, h.size(), fp) != h.size() ||
                std::fwrite(b.data(), 1, b.size(), fp) != b.size()) {
                std::fclose(fp);
                return SaveStateFileOps::WriteOutcome::WriteFailed;
            }
            if (std::fflush(fp) != 0) {
                std::fclose(fp);
                return SaveStateFileOps::WriteOutcome::WriteFailed;
            }
            int rc = 0;
            do {
                rc = ::fsync(fileno(fp));
            } while (rc == -1 && errno == EINTR);
            fsync_called = true;
            if (rc != 0) {
                std::fclose(fp);
                return SaveStateFileOps::WriteOutcome::WriteFailed;
            }
            if (std::fclose(fp) != 0) {
                return SaveStateFileOps::WriteOutcome::WriteFailed;
            }
            return SaveStateFileOps::WriteOutcome::Ok;
        };
        real_ops.exists = [](const std::string& p) { return fs::exists(p); };
        real_ops.get_size = [](const std::string& p) -> uint64_t {
            std::error_code ec;
            auto sz = fs::file_size(p, ec);
            return ec ? 0 : static_cast<uint64_t>(sz);
        };
        real_ops.rename = [&](const std::string& s, const std::string& d) {
            // Simulate UI listing right before rename on real filesystem.
            assert(ResolveSaveStateReadPath(real_slot, real_ops) == real_slot);
            std::error_code ec;
            fs::rename(s, d, ec);
            return !ec;
        };
        real_ops.remove = [](const std::string& p) {
            std::error_code ec;
            return fs::remove(p, ec);
        };

        auto res = WriteSaveStateAtomic(real_slot, new_hdr, new_body, real_ops);
        assert(fsync_called);
        assert(res == SaveStateAtomicResult::Ok);
        assert(!fs::exists(GetSaveStateTempPath(real_slot)));
        assert(!fs::exists(GetSaveStateBackupPath(real_slot)));

        std::ifstream ifs(real_slot, std::ios::binary);
        std::vector<uint8_t> got((std::istreambuf_iterator<char>(ifs)),
                                 std::istreambuf_iterator<char>());
        assert(got == new_full);
        fs::remove_all(dir);
    }

    std::cout << "ALL 15 savestate atomic tests PASSED\n";
    return 0;
}
