// SPDX-License-Identifier: Apache-2.0
// Oasis 1, after boot: turns the sleep and power-off pictures the Readom launcher
// copied from this Kindle's own system (boot/launcher/launcher-template.sh,
// kindle_assets) into the grey maps the EPDC framebuffer shows when the device
// sleeps or powers off (gralloc/framebuffer.cpp), and hands the Kindle's reading fonts to
// applications in the shared Fonts folder. Nothing of Amazon's is in the image;
// each device brings its own.
#define LOG_TAG "DUETKindleAssets"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <log/log.h>
#include <png.h>
#include <ziparchive/zip_archive.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <string>
#include <vector>

namespace {
const char* kSource = "/duet-user/android/kindle-assets";
const char* kSleep = "/data/vendor/duet-sleep";
const char* kFonts = "/data/media/0/Fonts";
const int kWidth = 1072, kHeight = 1448;
const uid_t kMediaRw = 1023;
// A settings icon is a few kilobytes; an entry that says it inflates to more
// than this is not one, and is not written to /data.
const uint32_t kMaxIconBytes = 1 << 20;

std::vector<std::string> list(const std::string& dir, const char* suffix) {
    std::vector<std::string> out;
    DIR* d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        const std::string n = e->d_name;
        if (n.size() > strlen(suffix) && n.compare(n.size() - strlen(suffix), std::string::npos, suffix) == 0)
            out.push_back(n);
    }
    closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

// PNG -> binary PGM of the panel's size, written next to and renamed over the
// target so the framebuffer never opens half a file. A smaller picture is
// centred on white when centre is set (the power-off pictures); a sleep picture
// has to be the panel's size.
bool convert(const std::string& png, const std::string& pgm, bool centre = false) {
    png_image image;
    memset(&image, 0, sizeof image);
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, png.c_str())) return false;
    image.format = PNG_FORMAT_GRAY;
    const int w = int(image.width), h = int(image.height);
    if (centre ? (w > kWidth || h > kHeight) : (w != kWidth || h != kHeight)) { png_image_free(&image); return false; }
    std::vector<png_byte> read(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, read.data(), 0, nullptr)) return false;
    std::vector<png_byte> pixels(size_t(kWidth) * kHeight, 0xff);
    const int left = (kWidth - w) / 2, top = (kHeight - h) / 2;
    for (int y = 0; y < h; ++y)
        memcpy(&pixels[size_t(top + y) * kWidth + left], &read[size_t(y) * w], size_t(w));
    const std::string tmp = pgm + ".tmp";
    FILE* f = fopen(tmp.c_str(), "we");
    if (!f) return false;
    fprintf(f, "P5\n%d %d\n255\n", kWidth, kHeight);
    const bool ok = fwrite(pixels.data(), 1, pixels.size(), f) == pixels.size();
    if (fclose(f) != 0 || !ok || chmod(tmp.c_str(), 0644) != 0 || rename(tmp.c_str(), pgm.c_str()) != 0) {
        unlink(tmp.c_str());
        return false;
    }
    return true;
}

bool copy(const std::string& from, const std::string& to) {
    const int in = open(from.c_str(), O_RDONLY | O_CLOEXEC);
    if (in < 0) return false;
    const std::string tmp = to + ".tmp";
    const int out = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0664);
    bool ok = out >= 0;
    char buf[65536];
    ssize_t n;
    while (ok && (n = read(in, buf, sizeof buf)) > 0) ok = write(out, buf, n) == n;
    close(in);
    if (out >= 0 && close(out) != 0) ok = false;
    ok = ok && chown(tmp.c_str(), kMediaRw, kMediaRw) == 0 && rename(tmp.c_str(), to.c_str()) == 0;
    if (!ok) unlink(tmp.c_str());
    return ok;
}

bool exists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }

// The Kindle settings booklet's icons (settings-assets.jar, copied by the launcher)
// for the reader settings (aosp-settings 0015), each written beside its name and
// renamed over it. The jar is the Kindle's own, so what is in it is taken as found,
// short of an entry too large to be an icon.
int extractSettingsIcons(const std::string& jar, const std::string& dir, int* failed) {
    ZipArchiveHandle zip;
    if (OpenArchive(jar.c_str(), &zip) != 0) { CloseArchive(zip); return 0; }
    void* cookie;
    const ZipString prefix("com/amazon/kindle/settings/resources/assets/");
    const ZipString suffix("_icon.png");
    int count = 0;
    if (StartIteration(zip, &cookie, &prefix, &suffix) == 0) {
        ZipEntry entry;
        ZipString name;
        while (Next(cookie, &entry, &name) == 0) {
            const std::string path(reinterpret_cast<const char*>(name.name), name.name_length);
            if (entry.uncompressed_length > kMaxIconBytes) {
                ALOGW("%s: %u bytes, not extracted", path.c_str(), entry.uncompressed_length);
                ++*failed;
                continue;
            }
            const std::string to = dir + "/" + path.substr(path.rfind('/') + 1);
            const std::string tmp = to + ".tmp";
            const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
            bool ok = fd >= 0 && ExtractEntryToFile(zip, &entry, fd) == 0;
            if (fd >= 0 && close(fd) != 0) ok = false;
            ok = ok && chmod(tmp.c_str(), 0644) == 0 && rename(tmp.c_str(), to.c_str()) == 0;
            if (ok) ++count; else { unlink(tmp.c_str()); ++*failed; }
        }
        EndIteration(cookie);
    }
    CloseArchive(zip);
    return count;
}

// A font for the reader settings, readable by the Settings application.
bool copyPublic(const std::string& from, const std::string& to) {
    const int in = open(from.c_str(), O_RDONLY | O_CLOEXEC);
    if (in < 0) return false;
    const std::string tmp = to + ".tmp";
    const int out = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    bool ok = out >= 0;
    char buf[65536];
    ssize_t n;
    while (ok && (n = read(in, buf, sizeof buf)) > 0) ok = write(out, buf, n) == n;
    close(in);
    if (out >= 0 && close(out) != 0) ok = false;
    ok = ok && chmod(tmp.c_str(), 0644) == 0 && rename(tmp.c_str(), to.c_str()) == 0;
    if (!ok) unlink(tmp.c_str());
    return ok;
}
}  // namespace

int main() {
    int pictures = 0, fonts = 0, failed = 0;
    for (const auto& n : list(std::string(kSource) + "/sleep", ".png")) {
        const std::string pgm = std::string(kSleep) + "/" + n.substr(0, n.size() - 4) + ".pgm";
        if (exists(pgm)) { ++pictures; continue; }
        if (convert(std::string(kSource) + "/sleep/" + n, pgm)) ++pictures; else ++failed;
    }
    // The pictures the panel keeps after a power-off (gralloc/framebuffer.cpp,
    // shutdownLoop): off.png and battery.png, named by the launcher. Converted
    // again on every boot, as they are two and the launcher may bring newer ones.
    const std::string power = std::string(kSleep) + "/power";
    // The service's umask would leave it 0700, closed to surfaceflinger.
    if (mkdir(power.c_str(), 0755) == 0 || errno == EEXIST) chmod(power.c_str(), 0755);
    for (const auto& n : list(std::string(kSource) + "/power", ".png")) {
        if (convert(std::string(kSource) + "/power/" + n, power + "/" + n.substr(0, n.size() - 4) + ".pgm", true))
            ++pictures;
        else
            ++failed;
    }
    // The Kindle's settings icons and Amazon Ember, for the reader settings.
    const std::string ui = std::string(kSleep) + "/kindle-ui";
    int ui_items = 0;
    if (mkdir(ui.c_str(), 0755) == 0 || errno == EEXIST) chmod(ui.c_str(), 0755);
    ui_items += extractSettingsIcons(std::string(kSource) + "/kindle-ui/settings-assets.jar", ui, &failed);
    for (const char* f : {"Amazon-Ember-Regular.ttf", "Amazon-Ember-Bold.ttf"}) {
        const std::string from = std::string(kSource) + "/fonts/" + f;
        if (!exists(from)) continue;
        if (copyPublic(from, ui + "/" + f)) ++ui_items; else ++failed;
    }
    if (mkdir(kFonts, 0775) == 0) chown(kFonts, kMediaRw, kMediaRw);
    for (const auto& n : list(std::string(kSource) + "/fonts", ".ttf")) {
        const std::string to = std::string(kFonts) + "/" + n;
        if (exists(to)) { ++fonts; continue; }
        if (copy(std::string(kSource) + "/fonts/" + n, to)) ++fonts; else ++failed;
    }
    ALOGI("sleep pictures %d, fonts %d, settings icons and fonts %d, failed %d", pictures, fonts, ui_items, failed);
    return 0;
}
