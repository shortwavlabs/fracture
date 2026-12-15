// FRACTURE — user presets (see UserPresets.h).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "UserPresets.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <regex>
#include <string>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shobjidl.h>
 #include <shlobj.h>
 #pragma comment (lib, "ole32.lib")
 #pragma comment (lib, "shell32.lib")
#endif

namespace fracture::userpresets
{
namespace
{
std::atomic<WriteFault> g_fault { WriteFault::none };

const juce::String kDamaged ("This preset file is damaged.");

bool isWindowsDeviceName (const juce::String& name)
{
    const auto stem = name.upToFirstOccurrenceOf (".", false, false).toUpperCase();
    for (auto* fixed : { "CON", "PRN", "AUX", "NUL" })
        if (stem == fixed)
            return true;
    return stem.length() == 4 && (stem.startsWith ("COM") || stem.startsWith ("LPT"))
           && stem[3] >= '1' && stem[3] <= '9';
}

// What the listing keeps: never a hidden file, which is also how a temporary
// file left by an interrupted save is told apart (on Windows too).
bool listable (const juce::String& name) { return name.isNotEmpty() && ! name.startsWithChar ('.'); }

// A plain decimal number, with a point or one decimal comma (a host's C++
// locale can write either). No NaN, infinity or hexadecimal.
bool plainNumber (const juce::String& text, double& value)
{
    static const std::regex pattern ("^[+-]?([0-9]+([.,][0-9]*)?|[.,][0-9]+)([eE][+-]?[0-9]+)?$");
    const auto s = text.toStdString();
    if (! std::regex_match (s, pattern))
        return false;
    value = text.replaceCharacter (',', '.').getDoubleValue();  // JUCE's own reader: locale-independent
    return std::isfinite (value);
}

juce::String number (double v)
{
    char text[40];
    std::snprintf (text, sizeof (text), "%.9g", v);
    return juce::String (text).replaceCharacter (',', '.');
}

bool renameOver (const juce::File& from, const juce::File& to)
{
   #if JUCE_WINDOWS
    for (int attempt = 0; attempt < 5; ++attempt)
    {
        if (MoveFileExW (from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        juce::Thread::sleep (100);  // a scanner or indexer can hold the target briefly
    }
    return false;
   #else
    return std::rename (from.getFullPathName().toRawUTF8(), to.getFullPathName().toRawUTF8()) == 0;
   #endif
}

// One rename that refuses an existing destination (checked by the caller).
bool renameOnce (const juce::File& from, const juce::File& to)
{
   #if JUCE_WINDOWS
    return MoveFileW (from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer()) != 0;
   #else
    return std::rename (from.getFullPathName().toRawUTF8(), to.getFullPathName().toRawUTF8()) == 0;
   #endif
}

bool writeAtomically (const juce::File& target, const juce::String& text)
{
    juce::MemoryOutputStream bytes;
    bytes.writeText (text, false, false, "\n");
    const auto fault = g_fault.load();
    const auto temp = target.getParentDirectory().getNonexistentChildFile (
        "." + target.getFileName() + "." + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()),
        ".tmp", false);
    struct Cleanup { juce::File file; ~Cleanup() { file.deleteFile(); } } cleanup { temp };
    if (fault == WriteFault::create)
        return false;
    {
        juce::FileOutputStream out (temp);
        if (! out.openedOk())
            return false;
        const auto size = fault == WriteFault::shortWrite ? bytes.getDataSize() / 2 : bytes.getDataSize();
        if (! out.write (bytes.getData(), size))
            return false;
        out.flush();
        if (out.getStatus().failed())
            return false;
    }
    if (temp.getSize() != (juce::int64) bytes.getDataSize())
        return false;  // a short write: the target is untouched
    if (fault == WriteFault::rename)
        return false;
    return renameOver (temp, target);
}

#if JUCE_WINDOWS
// Recycle or fail: SHFileOperation and IFileOperation delete permanently when an
// item cannot be recycled, and still report success. This sink refuses that.
class RecycleOnly final : public IFileOperationProgressSink
{
public:
    bool recycled = false;

    HRESULT __stdcall QueryInterface (REFIID riid, void** out) override
    {
        if (riid == IID_IUnknown || riid == __uuidof (IFileOperationProgressSink))
        {
            *out = static_cast<IFileOperationProgressSink*> (this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG __stdcall AddRef() override { return 1; }   // on the stack, outlives the operation
    ULONG __stdcall Release() override { return 1; }
    HRESULT __stdcall PreDeleteItem (DWORD flags, IShellItem*) override
    {
        return (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) != 0 ? S_OK : E_ABORT;
    }
    HRESULT __stdcall PostDeleteItem (DWORD, IShellItem*, HRESULT hr, IShellItem* newlyCreated) override
    {
        recycled = SUCCEEDED (hr) && newlyCreated != nullptr;
        return S_OK;
    }
    HRESULT __stdcall StartOperations() override { return S_OK; }
    HRESULT __stdcall FinishOperations (HRESULT) override { return S_OK; }
    HRESULT __stdcall PreRenameItem (DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT __stdcall PostRenameItem (DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall PreMoveItem (DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT __stdcall PostMoveItem (DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall PreCopyItem (DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT __stdcall PostCopyItem (DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall PreNewItem (DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT __stdcall PostNewItem (DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT __stdcall UpdateProgress (UINT, UINT) override { return S_OK; }
    HRESULT __stdcall ResetTimer() override { return S_OK; }
    HRESULT __stdcall PauseTimer() override { return S_OK; }
    HRESULT __stdcall ResumeTimer() override { return S_OK; }
};

bool moveToRecycleBin (const juce::File& file)
{
    const HRESULT co = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED);
    bool ok = false;
    IFileOperation* op = nullptr;
    IShellItem* item = nullptr;
    RecycleOnly sink;
    DWORD cookie = 0;
    if (SUCCEEDED (CoCreateInstance (CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS (&op)))
        && SUCCEEDED (op->SetOperationFlags (FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION
                                             | FOF_SILENT | FOF_NOERRORUI))
        && SUCCEEDED (SHCreateItemFromParsingName (file.getFullPathName().toWideCharPointer(), nullptr,
                                                   IID_PPV_ARGS (&item)))
        && SUCCEEDED (op->Advise (&sink, &cookie)))
    {
        BOOL aborted = FALSE;
        ok = SUCCEEDED (op->DeleteItem (item, nullptr)) && SUCCEEDED (op->PerformOperations())
             && SUCCEEDED (op->GetAnyOperationsAborted (&aborted)) && ! aborted && sink.recycled;
        op->Unadvise (cookie);
    }
    if (item != nullptr) item->Release();
    if (op != nullptr) op->Release();
    if (SUCCEEDED (co))
        CoUninitialize();
    return ok && ! file.exists();
}
#endif
} // namespace

void injectWriteFault (WriteFault f) { g_fault.store (f); }

juce::File defaultDirectory()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Shortwav Labs").getChildFile ("FRACTURE").getChildFile ("Presets");
}

juce::String nameError (const juce::String& name)
{
    if (name.isEmpty())
        return "Enter a name.";
    if (name.length() > kMaxNameLength)
        return "Names are limited to " + juce::String (kMaxNameLength) + " characters.";
    for (auto c : name)
        if (c < 0x20 || c == 0x7f || juce::String ("/\\:*?\"<>|").containsChar (c))
            return "Names cannot contain / \\ : * ? \" < > | or control characters.";
    if (name.startsWithChar ('.'))
        return "Names cannot start with a dot.";
    if (name.startsWithChar (' ') || name.endsWithChar (' '))
        return "Names cannot start or end with a space.";
    if (name.endsWithChar ('.'))
        return "Names cannot end with a dot.";
    if (isWindowsDeviceName (name))
        return "This name is reserved by Windows.";
    return {};
}

juce::String serialise (const Values& values)
{
    juce::XmlElement root (kRootTag);
    root.setAttribute ("formatVersion", kFormatVersion);
    root.setAttribute ("pluginVersion", juce::String (JucePlugin_VersionString));
    for (size_t i = 0; i < kStoredIds.size(); ++i)
    {
        auto* p = root.createNewChildElement ("PARAM");
        p->setAttribute ("id", kStoredIds[i]);
        p->setAttribute ("value", number (values[i]));
    }
    return root.toString();
}

juce::String parse (const juce::String& text, const juce::AudioProcessorValueTreeState& apvts, Values& out)
{
    if (text.contains ("<!DOCTYPE") || text.contains ("<!ENTITY"))
        return kDamaged;  // no DTD: XmlDocument would expand entities
    const auto root = juce::XmlDocument::parse (text);
    if (root == nullptr || ! root->hasTagName (kRootTag))
        return kDamaged;
    const auto version = root->getStringAttribute ("formatVersion");
    if (version.isEmpty() || ! version.containsOnly ("0123456789") || version.length() > 6)
        return kDamaged;
    if (version.getIntValue() > kFormatVersion)
        return "This preset was saved by a newer version of FRACTURE.";
    if (version.getIntValue() < 1)
        return kDamaged;

    Values values {};
    std::array<bool, kStoredIds.size()> seen {};
    for (auto* child : root->getChildIterator())
    {
        if (! child->hasTagName ("PARAM"))
            continue;
        const auto id = child->getStringAttribute ("id");
        const auto it = std::find_if (kStoredIds.begin(), kStoredIds.end(), [&] (const char* s) { return id == s; });
        if (it == kStoredIds.end())
            continue;  // not a preset parameter: ignored, never applied
        const auto index = size_t (it - kStoredIds.begin());
        if (seen[index])
            return kDamaged;
        seen[index] = true;
        double v = 0.0;
        if (! plainNumber (child->getStringAttribute ("value"), v))
            return kDamaged;
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id));
        if (param == nullptr)
            continue;
        const auto& range = param->getNormalisableRange();
        const double tolerance = 1.0e-6 * (range.end - range.start);
        if (v < range.start - tolerance || v > range.end + tolerance)
            return kDamaged;
        const bool stepped = dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr
                             || dynamic_cast<juce::AudioParameterBool*> (param) != nullptr;
        if (stepped && std::abs (v - std::round (v)) > 1.0e-6)
            return kDamaged;
        values[index] = float (juce::jlimit (double (range.start), double (range.end), v));
    }
    for (size_t i = 0; i < kStoredIds.size(); ++i)
        if (! seen[i] && apvts.getParameter (kStoredIds[i]) != nullptr)
            return kDamaged;
    out = values;
    return {};
}

juce::StringArray Library::names() const
{
    juce::StringArray result;
    for (const auto& f : dir.findChildFiles (juce::File::findFiles | juce::File::ignoreHiddenFiles, false,
                                             juce::String ("*") + kExtension))
        if (const auto name = f.getFileNameWithoutExtension(); listable (name) && f.hasFileExtension (kExtension))
            result.addIfNotAlreadyThere (name, true);
    result.sortNatural();
    return result;
}

juce::String Library::find (const juce::String& name) const
{
    for (const auto& n : names())
        if (n.equalsIgnoreCase (name))
            return n;
    return {};
}

Outcome Library::save (const juce::String& name, const Values& values, bool overwrite) const
{
    auto stored = find (name);
    if (stored.isEmpty())
    {
        if (const auto error = nameError (name); error.isNotEmpty())
            return { error, {} };
        if (fileFor (name).exists())
            return { "A file with this name already exists in the preset folder.", {} };
        stored = name;
    }
    else if (! overwrite)
    {
        return { "A preset with this name already exists.", stored };
    }
    if (! dir.isDirectory() && ! dir.createDirectory())
        return { "The preset folder could not be created.", {} };
    if (! writeAtomically (fileFor (stored), serialise (values)))
        return { "The preset could not be saved.", {} };
    return { {}, stored };
}

Outcome Library::load (const juce::String& name, const juce::AudioProcessorValueTreeState& apvts, Values& out) const
{
    const auto stored = find (name);
    if (stored.isEmpty())
        return { "This preset no longer exists.", {} };
    const auto file = fileFor (stored);
    if (file.getSize() > kMaxFileBytes)
        return { "This preset file is too large.", {} };
    if (const auto error = parse (file.loadFileAsString(), apvts, out); error.isNotEmpty())
        return { error, {} };
    return { {}, stored };
}

Outcome Library::rename (const juce::String& from, const juce::String& to) const
{
    const auto source = find (from);
    if (source.isEmpty())
        return { "This preset no longer exists.", {} };
    if (const auto error = nameError (to); error.isNotEmpty())
        return { error, {} };
    if (const auto other = find (to); other.isNotEmpty() && other != source)
        return { "A preset with this name already exists.", {} };
    const auto src = fileFor (source), dest = fileFor (to);
    if (dest.exists() && dest.getFileIdentifier() != src.getFileIdentifier())
        return { "A file with this name already exists in the preset folder.", {} };
    if (! renameOnce (src, dest))
        return { "The preset could not be renamed.", {} };
    return { {}, to };
}

Outcome Library::remove (const juce::String& name) const
{
    const auto stored = find (name);
    if (stored.isEmpty())
        return { "This preset no longer exists.", {} };
    const auto file = fileFor (stored);
    if (! trash)
        return file.deleteFile() ? Outcome { {}, stored } : Outcome { "The preset could not be deleted.", {} };
   #if JUCE_WINDOWS
    const bool moved = moveToRecycleBin (file);
   #else
    const bool moved = file.moveToTrash() && ! file.exists();
   #endif
    if (! moved)
        return { "The preset could not be moved to the Trash, so it was kept.", {} };
    return { {}, stored };
}
} // namespace fracture::userpresets
