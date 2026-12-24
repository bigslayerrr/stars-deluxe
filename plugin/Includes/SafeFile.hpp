#pragma once
// A small text file on the SD card that must never be lost : the settings, above all.
// Written in place, it is empty from the moment it is opened until the text is in: a power cut or a closed app there took everything.
// So the new text goes beside it first (NAME.new), whole and read back, and then takes its place. A NAME.new that is whole is never
// older than the file: whoever reads next finishes the move. Its last line says that it is whole.
#include <string>

#include <CTRPluginFramework.hpp>

namespace OneScreen
{
namespace SafeFile
{
    enum class Got { Found, Missing, Failed };      // Failed: it is there and can't be read. Write nothing then.

    inline const char *Whole(void) { return "# (whole)"; }
    // `text` without the last-line marks.
    inline std::string Plain(const std::string &text)
    {
        const std::string mark = Whole();
        std::string out;
        for (size_t at = 0; at < text.size();)
        {
            const size_t nl = text.find('\n', at), end = nl == std::string::npos ? text.size() : nl + 1;
            std::string line = text.substr(at, end - at);
            const std::string kept = line;
            while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
            if (line != mark) out += kept;
            at = end;
        }
        return out;
    }
    inline bool IsWhole(const std::string &text)
    {
        const std::string mark = std::string("\n") + Whole() + "\n";
        return text.size() >= mark.size() && text.compare(text.size() - mark.size(), mark.size(), mark) == 0;
    }

    inline bool ReadAll(const std::string &path, std::string &text)
    {
        using CTRPluginFramework::File;
        File file;
        if (File::Open(file, path, File::READ) != File::SUCCESS) return false;
        text.assign((size_t)file.GetSize(), '\0');
        const bool ok = text.empty() || file.Read(&text[0], text.size()) == File::SUCCESS;
        file.Close();
        if (!ok) text.clear();
        return ok;
    }
    inline bool WriteAll(const std::string &path, const std::string &text)
    {
        using CTRPluginFramework::File;
        File file;
        if (File::Open(file, path, File::WRITE | File::CREATE | File::TRUNCATE | File::SYNC) != File::SUCCESS) return false;
        const bool ok = file.Write(text.data(), text.size()) == File::SUCCESS;
        file.Close();
        return ok;
    }

    // NAME.new is whole and holds `full`: it takes the file's place. It is not written again on the way, it may be the only copy.
    inline bool Settle(const std::string &path, const std::string &full)
    {
        using CTRPluginFramework::File;
        const std::string beside = path + ".new";
        if (File::Exists(path) == 1) File::Remove(path);
        if (File::Rename(beside, path) == File::SUCCESS) return true;
        // It can't be moved (something holds the file open): in place, with the whole text beside it until that is done.
        if (!WriteAll(path, full)) return false;
        File::Remove(beside);
        return true;
    }

    // The whole new text in place of the file. False: not saved now (the old text is still there, or the new one waits beside it).
    inline bool Write(const std::string &path, const std::string &text)
    {
        using CTRPluginFramework::File;
        const std::string beside = path + ".new";
        std::string full = Plain(text), back;
        // A whole one still waits there (the file could not be replaced last time): that first, or neither would be whole.
        if (File::Exists(beside) == 1 && ReadAll(beside, back) && IsWhole(back) && !Settle(path, back)) return false;
        if (full.empty() || full.back() != '\n') full += '\n';
        full += std::string(Whole()) + "\n";
        if (!WriteAll(beside, full) || !ReadAll(beside, back) || back != full)
        {
            File::Remove(beside);
            return false;
        }
        return Settle(path, full);
    }

    inline Got Read(const std::string &path, std::string &text)
    {
        using CTRPluginFramework::File;
        const std::string beside = path + ".new";
        text.clear();
        if (File::Exists(beside) == 1)
        {
            std::string waiting;
            if (ReadAll(beside, waiting) && IsWhole(waiting))
            {
                text = Plain(waiting);
                Settle(path, waiting);
                return Got::Found;
            }
            // Half of it: the file itself was not touched yet. The next Write starts it anew.
        }
        if (File::Exists(path) != 1) return Got::Missing;
        if (!ReadAll(path, text)) return Got::Failed;
        text = Plain(text);
        return text.empty() ? Got::Missing : Got::Found;      // empty: an older build was stopped while it wrote
    }
}
}
