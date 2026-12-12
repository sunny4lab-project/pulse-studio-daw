#pragma once
// Online update: checks the project's GitHub releases, downloads the package for this
// platform, verifies it against the release's SHA256SUMS.txt and hands it to the platform
// installer. Nothing happens while audio is live, recording or playing, and nothing is
// installed without the operator pressing Install.
//
// Release convention (produced by the CI release job as a *draft*; the owner publishes it):
//   PulseStudio-<version>-Windows-Setup.exe   PulseStudio-<version>-macOS.dmg
//   pulse-studio_<version>_amd64.deb          SHA256SUMS.txt ("<hex>  <file name>" lines)
// Draft releases are invisible to the public API, so unpublished builds are never offered.
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <functional>
#include <optional>

namespace pulse::update {

#ifndef PULSE_VERSION
 #define PULSE_VERSION "0.0.0"
#endif
inline juce::String currentVersion() { return PULSE_VERSION; }

constexpr const char* defaultFeed = "https://api.github.com/repos/sunny4lab-project/pulse-studio-daw/releases?per_page=30";
constexpr const char* trustedAssetPrefix = "https://github.com/sunny4lab-project/pulse-studio-daw/releases/download/";
constexpr const char* sumsName = "SHA256SUMS.txt";
constexpr juce::int64 maxFeedBytes = 4 * 1024 * 1024, maxSumsBytes = 64 * 1024, maxPackageBytes = 512ll * 1024 * 1024;

// ---- Versions: major.minor.patch[-prerelease]; a release sorts after its prereleases ----------
struct Version {
  int major = 0, minor = 0, patch = 0;
  juce::String pre;
  bool valid = false;
  static Version parse(juce::String s) {
    Version v;
    s = s.trim();
    if (s.startsWithIgnoreCase("v")) s = s.substring(1);
    const auto core = s.upToFirstOccurrenceOf("-", false, false);
    v.pre = s.fromFirstOccurrenceOf("-", false, false);
    juce::StringArray parts;
    parts.addTokens(core, ".", "");
    if (parts.size() < 2 || parts.size() > 3) return v;
    for (auto& p : parts) if (p.isEmpty() || !p.containsOnly("0123456789") || p.length() > 6) return v;
    v.major = parts[0].getIntValue();
    v.minor = parts[1].getIntValue();
    v.patch = parts.size() > 2 ? parts[2].getIntValue() : 0;
    v.valid = true;
    return v;
  }
  // <0, 0, >0. Prerelease labels compare by their text, with a trailing number compared numerically (rc2 < rc10).
  static int compare(const Version& a, const Version& b) {
    for (auto d : {a.major - b.major, a.minor - b.minor, a.patch - b.patch}) if (d != 0) return d;
    if (a.pre == b.pre) return 0;
    if (a.pre.isEmpty()) return 1;
    if (b.pre.isEmpty()) return -1;
    const auto ta = a.pre.trimCharactersAtEnd("0123456789"), tb = b.pre.trimCharactersAtEnd("0123456789");
    if (ta != tb) return ta.compare(tb);
    return a.pre.substring(ta.length()).getIntValue() - b.pre.substring(tb.length()).getIntValue();
  }
  juce::String toString() const { return juce::String(major) + "." + juce::String(minor) + "." + juce::String(patch) + (pre.isEmpty() ? "" : "-" + pre); }
};

struct Asset { juce::String name, url; juce::int64 size = 0; };
struct Release {
  juce::String tag, title, notes, page;
  Version version;
  bool prerelease = false;
  juce::Array<Asset> assets;
  const Asset* find(const juce::String& name) const { for (auto& a : assets) if (a.name == name) return &a; return nullptr; }
};

// Published releases from the GitHub REST list; drafts and unparsable tags are skipped.
inline juce::Array<Release> parseReleases(const juce::String& json) {
  juce::Array<Release> out;
  const auto root = juce::JSON::parse(json);
  if (auto* list = root.getArray()) for (auto& r : *list) {
    if (!r.isObject() || (bool)r["draft"]) continue;
    Release rel;
    rel.tag = r["tag_name"].toString();
    rel.version = Version::parse(rel.tag);
    if (!rel.version.valid) continue;
    rel.title = r["name"].toString();
    rel.notes = r["body"].toString().substring(0, 4000);
    rel.page = r["html_url"].toString();
    rel.prerelease = (bool)r["prerelease"] || rel.version.pre.isNotEmpty();
    if (auto* assets = r["assets"].getArray()) for (auto& a : *assets)
      rel.assets.add({a["name"].toString(), a["browser_download_url"].toString(), (juce::int64)a["size"]});
    out.add(std::move(rel));
  }
  return out;
}

// The package file name this build installs from, for a release version.
inline juce::String packageName(const Version& v) {
#if JUCE_WINDOWS
  return "PulseStudio-" + v.toString() + "-Windows-Setup.exe";
#elif JUCE_MAC
  return "PulseStudio-" + v.toString() + "-macOS.dmg";
#else
 #if defined(__aarch64__)
  return "pulse-studio_" + v.toString() + "_arm64.deb";
 #else
  return "pulse-studio_" + v.toString() + "_amd64.deb";
 #endif
#endif
}

// Newest release above `current`; prereleases only when asked for.
inline std::optional<Release> pickUpdate(const juce::Array<Release>& releases, const Version& current, bool includePrereleases) {
  std::optional<Release> best;
  for (auto& r : releases) {
    if (r.prerelease && !includePrereleases) continue;
    if (Version::compare(r.version, current) <= 0) continue;
    if (!best || Version::compare(r.version, best->version) > 0) best = r;
  }
  return best;
}

// Hash for `file` in a SHA256SUMS listing ("<64 hex>  <name>", optional '*' before the name).
inline juce::String expectedHash(const juce::String& sums, const juce::String& file) {
  for (auto line : juce::StringArray::fromLines(sums)) {
    line = line.trim();
    const auto hash = line.upToFirstOccurrenceOf(" ", false, false).toLowerCase();
    auto name = line.fromFirstOccurrenceOf(" ", false, false).trim();
    if (name.startsWithChar('*')) name = name.substring(1);
    if (name == file && hash.length() == 64 && hash.containsOnly("0123456789abcdef")) return hash;
  }
  return {};
}

inline juce::String sha256Of(const juce::File& f) {
  juce::FileInputStream in(f);
  if (!in.openedOk()) return {};
  return juce::SHA256(in).toHexString().toLowerCase();
}

// ---- Updater: one background task at a time; the UI polls snapshot() --------------------------
class Updater : private juce::Thread {
public:
  enum class State { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed };
  struct Snapshot {
    State state = State::Idle;
    juce::String message, version, notes, page;
    double progress = 0;
    juce::File package;
  };

  // feed: the releases list URL. A different feed (tests, staging) may use file:// assets;
  // the default feed accepts packages only from this project's GitHub release downloads.
  explicit Updater(juce::String feed = defaultFeed, juce::File folder = {})
      : juce::Thread("Pulse update"), feedUrl(std::move(feed)),
        downloads(folder != juce::File() ? folder : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Pulse Studio").getChildFile("Updates")) {}
  ~Updater() override { stopThread(4000); }

  std::function<bool()> safeToRun;   // false while the Broadcast output is armed, playing or recording
  bool includePrereleases = false;

  Snapshot snapshot() const { const juce::ScopedLock l(lock); return snap; }
  bool busy() const { return isThreadRunning(); }

  juce::String check() { return start(Task::Check); }
  juce::String download() {
    { const juce::ScopedLock l(lock); if (!found) return "Check for updates first."; }
    return start(Task::Download);
  }
  void cancel() { signalThreadShouldExit(); }

  // Hands the verified package to the platform installer. Returns what happens next.
  juce::String install(std::function<void()> quitApp) {
    if (safeToRun && !safeToRun()) return "Disarm the Broadcast output, stop playback and recording before installing.";
    const auto s = snapshot();
    if (s.state != State::Ready || !s.package.existsAsFile()) return "Download and verify the update first.";
    if (sha256Of(s.package) != verifiedHash) { set(State::Failed, "The downloaded file changed after it was verified. Download it again."); return snapshot().message; }
#if JUCE_WINDOWS
    if (!s.package.startAsProcess()) return "Could not start the installer.";
    if (quitApp) quitApp();   // normal quit path (asks to save); the installer replaces the app
    return "The installer is running. Pulse Studio closes so it can be replaced.";
#elif JUCE_MAC
    juce::ignoreUnused(quitApp);
    if (!s.package.startAsProcess()) return "Could not open the disk image.";
    return "The disk image is open. Quit Pulse Studio, drag it to Applications and replace the old copy.";
#else
    juce::ignoreUnused(quitApp);
    const auto command = "sudo apt install \"" + s.package.getFullPathName() + "\"";
    juce::SystemClipboard::copyTextToClipboard(command);
    s.package.revealToUser();
    return "Copied to the clipboard: " + command + " - run it in a terminal after quitting Pulse Studio.";
#endif
  }

private:
  enum class Task { Check, Download };
  juce::String feedUrl;
  juce::File downloads;
  juce::CriticalSection lock;
  Snapshot snap;
  std::optional<Release> found;
  juce::String verifiedHash;
  std::atomic<Task> task{Task::Check};

  juce::String start(Task t) {
    if (isThreadRunning()) return "An update task is already running.";
    if (safeToRun && !safeToRun()) return "Disarm the Broadcast output, stop playback and recording first. Updates never run during a show.";
    task = t;
    set(t == Task::Check ? State::Checking : State::Downloading, t == Task::Check ? "Checking for updates..." : "Downloading...");
    startThread(juce::Thread::Priority::low);
    return {};
  }
  void set(State s, const juce::String& message, double progress = 0) {
    const juce::ScopedLock l(lock);
    snap.state = s; snap.message = message; snap.progress = progress;
  }
  bool trusted(const juce::String& url) const {
    if (feedUrl == defaultFeed) return url.startsWith(trustedAssetPrefix);
    return url.startsWith("https://") || url.startsWith("file:");
  }
  std::unique_ptr<juce::InputStream> open(const juce::String& url, int timeoutMs) const {
    const juce::URL u(url);
    if (u.isLocalFile()) return u.getLocalFile().createInputStream();
    int status = 0;
    auto in = u.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                                    .withConnectionTimeoutMs(timeoutMs).withNumRedirectsToFollow(5).withStatusCode(&status)
                                    .withExtraHeaders("Accept: application/vnd.github+json\r\nUser-Agent: PulseStudio/" + currentVersion()));
    if (status != 200) return nullptr;   // 403 rate limit, 404, server errors: never parse an error page as data
    return in;
  }
  juce::String fetchText(const juce::String& url, juce::int64 limit, juce::String& error) {
    auto in = open(url, 15000);
    if (!in) { error = "Could not reach the update server. Check the network connection."; return {}; }
    juce::MemoryOutputStream out;
    char buffer[16384];
    while (!in->isExhausted() && !threadShouldExit()) {
      const auto n = in->read(buffer, sizeof(buffer));
      if (n <= 0) break;
      if (out.getDataSize() + (size_t)n > (size_t)limit) { error = "The update server sent more data than expected."; return {}; }
      out.write(buffer, (size_t)n);
    }
    return out.toUTF8();
  }

  void run() override {
    if (task == Task::Check) runCheck(); else runDownload();
  }
  void runCheck() {
    juce::String error;
    const auto json = fetchText(feedUrl, maxFeedBytes, error);
    if (threadShouldExit()) { set(State::Idle, "Cancelled."); return; }
    if (error.isNotEmpty()) { set(State::Failed, error); return; }
    if (!juce::JSON::parse(json).isArray()) { set(State::Failed, "The update server sent an unexpected reply. Try again later."); return; }
    const auto releases = parseReleases(json);
    const auto current = Version::parse(currentVersion());
    auto best = pickUpdate(releases, current, includePrereleases);
    const juce::ScopedLock l(lock);
    found.reset(); verifiedHash.clear(); snap.package = juce::File();
    if (!best) {
      snap.state = State::UpToDate; snap.version.clear(); snap.notes.clear(); snap.page.clear();
      snap.message = "Pulse Studio " + currentVersion() + " is up to date" + (includePrereleases ? " (including release candidates)." : ".");
      return;
    }
    const auto name = packageName(best->version);
    snap.version = best->version.toString(); snap.notes = best->notes; snap.page = best->page;
    if (!best->find(name) || !best->find(sumsName)) {
      snap.state = State::Failed;
      snap.message = "Version " + snap.version + " is available but has no verified package for this platform. See the release page.";
      return;
    }
    found = std::move(best);
    snap.state = State::Available;
    snap.message = "Version " + snap.version + (found->prerelease ? " (release candidate)" : "") + " is available.";
  }
  void runDownload() {
    Release rel; { const juce::ScopedLock l(lock); rel = *found; }
    const auto name = packageName(rel.version);
    const auto* asset = rel.find(name);
    const auto* sums = rel.find(sumsName);
    if (!trusted(asset->url) || !trusted(sums->url)) { set(State::Failed, "The update package is not hosted where expected; not downloading it."); return; }
    if (asset->size > maxPackageBytes) { set(State::Failed, "The update package is larger than expected."); return; }
    juce::String error;
    const auto expected = expectedHash(fetchText(sums->url, maxSumsBytes, error), name);
    if (error.isNotEmpty()) { set(State::Failed, error); return; }
    if (expected.isEmpty()) { set(State::Failed, "The release has no checksum for " + name + "; not downloading it."); return; }

    const auto folder = downloads.getChildFile(rel.version.toString());
    if (!folder.createDirectory()) { set(State::Failed, "Could not create the download folder."); return; }
    const auto target = folder.getChildFile(name), partial = folder.getChildFile(name + ".part");
    partial.deleteFile();
    {
      auto in = open(asset->url, 20000);
      if (!in) { set(State::Failed, "Could not download the update. Check the network connection."); return; }
      juce::FileOutputStream out(partial);
      if (!out.openedOk()) { set(State::Failed, "Could not write the download folder."); return; }
      const double total = (double)std::max<juce::int64>(1, asset->size > 0 ? asset->size : in->getTotalLength());
      juce::HeapBlock<char> buffer(65536);
      juce::int64 got = 0;
      while (!in->isExhausted()) {
        if (threadShouldExit()) { out.flush(); partial.deleteFile(); set(State::Available, "Download cancelled."); return; }
        const auto n = in->read(buffer.get(), 65536);
        if (n <= 0) break;
        got += n;
        if (got > maxPackageBytes || !out.write(buffer.get(), (size_t)n)) { partial.deleteFile(); set(State::Failed, "The download failed."); return; }
        set(State::Downloading, "Downloading " + juce::File::descriptionOfSizeInBytes(got) + "...", got / total);
      }
      out.flush();
    }
    const auto actual = sha256Of(partial);
    if (actual != expected) { partial.deleteFile(); set(State::Failed, "The download does not match the release checksum and was deleted."); return; }
    target.deleteFile();
    if (!partial.moveFileTo(target)) { set(State::Failed, "Could not finish the download."); return; }
    const juce::ScopedLock l(lock);
    verifiedHash = actual;
    snap.package = target;
    snap.state = State::Ready; snap.progress = 1;
    snap.message = "Version " + rel.version.toString() + " downloaded and verified (SHA-256). Ready to install.";
  }
};

} // namespace pulse::update
