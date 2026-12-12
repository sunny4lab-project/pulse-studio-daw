#pragma once
// Native regression for the online update path, against a local release feed (file:// URLs):
// versions, channel selection, checksum verification, tampered and missing packages, and the
// rule that nothing runs while audio is live.
#include "OnlineUpdate.h"
#include "TestDiagnostics.h"

namespace pulse {

inline bool testOnlineUpdate() {
  using namespace juce;
  using namespace update;
  auto fail = [](int line) { return testFailure(__FILE__, line); };

  // Versions.
  auto cmp = [](const char* a, const char* b) { return Version::compare(Version::parse(a), Version::parse(b)); };
  if (!(cmp("0.29.0", "0.28.9") > 0 && cmp("v0.30.0", "0.29.0") > 0 && cmp("0.29.0", "0.29.0-rc1") > 0
        && cmp("0.29.0-rc2", "0.29.0-rc10") < 0 && cmp("1.0", "1.0.0") == 0 && cmp("0.29.1-rc1", "0.29.0") > 0))
    return fail(__LINE__);
  if (Version::parse("latest").valid || Version::parse("1.x.0").valid || !Version::parse(currentVersion()).valid) return fail(__LINE__);

  const auto dir = File::getSpecialLocation(File::tempDirectory).getChildFile("pulse-update-test-" + String(Random::getSystemRandom().nextInt64()));
  dir.createDirectory();
  struct Cleanup { File d; ~Cleanup() { d.deleteRecursively(); } } cleanup{dir};
  const auto current = Version::parse(currentVersion());
  const Version stable{current.major, current.minor + 1, 0, {}, true}, candidate{current.major, current.minor + 2, 0, "rc1", true};

  // A release with a package and checksums; returns the JSON object.
  auto makeRelease = [&](const Version& v, bool prerelease, bool draft, bool withPackage, const String& sumsOverride = {}) {
    const auto folder = dir.getChildFile(v.toString());folder.createDirectory();
    const auto pkg = folder.getChildFile(packageName(v));
    pkg.replaceWithText("package " + v.toString() + String::repeatedString("x", 200000));
    const auto sums = folder.getChildFile(sumsName);
    sums.replaceWithText(sumsOverride.isNotEmpty() ? sumsOverride : sha256Of(pkg) + "  " + pkg.getFileName() + "\n" + String::repeatedString("0", 64) + "  other.bin\n");
    auto* r = new DynamicObject();
    r->setProperty("tag_name", "v" + v.toString());r->setProperty("name", "Pulse Studio " + v.toString());
    r->setProperty("draft", draft);r->setProperty("prerelease", prerelease);r->setProperty("body", "Notes for " + v.toString());
    Array<var> assets;
    auto add = [&](const File& f) { auto* a = new DynamicObject(); a->setProperty("name", f.getFileName());
      a->setProperty("browser_download_url", URL(f).toString(false)); a->setProperty("size", f.getSize()); assets.add(var(a)); };
    if (withPackage) add(pkg);
    add(sums);
    r->setProperty("assets", assets);
    return var(r);
  };
  auto writeFeed = [&](Array<var> releases) { auto f = dir.getChildFile("feed.json"); f.replaceWithText(JSON::toString(var(releases))); return URL(f).toString(false); };
  auto wait = [](Updater& u) { for (int i = 0; i < 1000 && u.busy(); ++i) Thread::sleep(10); return u.snapshot(); };

  const Version older{current.major, current.minor > 0 ? current.minor - 1 : 0, 0, {}, true};
  const Version unpublished{current.major + 1, 0, 0, {}, true};
  const auto feed = writeFeed({makeRelease(older, false, false, true), makeRelease(stable, false, false, true),
                               makeRelease(candidate, true, false, true), makeRelease(unpublished, false, true, true)});
  bool safe = true;
  {
    Updater u(feed, dir.getChildFile("downloads"));
    u.safeToRun = [&] { return safe; };
    // Never while audio is live.
    safe = false;
    if (u.check().isEmpty() || u.busy()) return fail(__LINE__);
    safe = true;
    // Stable channel: the newest published stable release; the draft is never offered.
    if (u.check().isNotEmpty()) return fail(__LINE__);
    auto s = wait(u);
    if (s.state != Updater::State::Available || s.version != stable.toString()) return fail(__LINE__);
    // Download: verified against SHA256SUMS.txt.
    safe = false;
    if (u.download().isEmpty()) return fail(__LINE__);
    safe = true;
    if (u.download().isNotEmpty()) return fail(__LINE__);
    s = wait(u);
    if (s.state != Updater::State::Ready || !s.package.existsAsFile() || s.package.getFileName() != packageName(stable)) return fail(__LINE__);
    if (sha256Of(s.package) != sha256Of(dir.getChildFile(stable.toString()).getChildFile(packageName(stable)))) return fail(__LINE__);
    if (s.package.getSiblingFile(s.package.getFileName() + ".part").exists()) return fail(__LINE__);
    // Install refuses while unsafe (Broadcast armed, playing or recording) and refuses a file changed after verification.
    safe = false;
    if (!u.install({}).containsIgnoreCase("Disarm the Broadcast output")) return fail(__LINE__);
    safe = true;
    s.package.appendText("tampered");
    if (!u.install({}).containsIgnoreCase("changed") || u.snapshot().state != Updater::State::Failed) return fail(__LINE__);
    // Release-candidate channel.
    u.includePrereleases = true;
    if (u.check().isNotEmpty()) return fail(__LINE__);
    s = wait(u);
    if (s.state != Updater::State::Available || s.version != candidate.toString()) return fail(__LINE__);
  }
  {
    // A package that does not match its checksum is deleted, never offered for install.
    const auto bad = writeFeed({makeRelease(stable, false, false, true, String::repeatedString("ab", 32) + "  " + packageName(stable) + "\n")});
    Updater u(bad, dir.getChildFile("downloads-bad"));
    u.check(); wait(u);
    if (u.download().isNotEmpty()) return fail(__LINE__);
    const auto s = wait(u);
    if (s.state != Updater::State::Failed || !s.message.containsIgnoreCase("checksum")) return fail(__LINE__);
    if (dir.getChildFile("downloads-bad").findChildFiles(File::findFiles, true, "*").size() != 0) return fail(__LINE__);
  }
  {
    // No package for this platform: reported, not downloadable.
    Updater u(writeFeed({makeRelease(stable, false, false, false)}), dir.getChildFile("downloads-none"));
    u.check();
    const auto s = wait(u);
    if (s.state != Updater::State::Failed || !s.message.containsIgnoreCase("platform") || u.download().isEmpty()) return fail(__LINE__);
  }
  {
    // Up to date, and an unreachable feed reports a network problem.
    Updater u(writeFeed({makeRelease(older, false, false, true)}), dir.getChildFile("downloads-old"));
    u.check();
    if (wait(u).state != Updater::State::UpToDate) return fail(__LINE__);
    Updater offline(URL(dir.getChildFile("missing.json")).toString(false), dir.getChildFile("downloads-offline"));
    offline.check();
    if (wait(offline).state != Updater::State::Failed) return fail(__LINE__);
    // An error reply (for example a rate limit) is reported, never read as "up to date".
    const auto errorReply = dir.getChildFile("error.json");errorReply.replaceWithText("{\"message\":\"API rate limit exceeded\"}");
    Updater limited(URL(errorReply).toString(false), dir.getChildFile("downloads-limited"));
    limited.check();
    if (wait(limited).state != Updater::State::Failed) return fail(__LINE__);
  }
  {
    // The real feed only accepts packages from this project's release downloads.
    Updater u;
    if (!String(trustedAssetPrefix).startsWith("https://github.com/sunny4lab-project/pulse-studio-daw/")) return fail(__LINE__);
  }
  testLogLine("online update: channels, checksum, tampering, missing package and live guard checked against a local feed");
  return true;
}

} // namespace pulse
