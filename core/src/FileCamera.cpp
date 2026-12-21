#include "aoi/FileCamera.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#include <objbase.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
#endif

namespace fs = std::filesystem;

namespace aoi {
    namespace {

#ifdef _WIN32
        // GDI+ based loader supports BMP/PNG/JPG/GIF/TIFF natively. GDI+ ships with
        // Windows so no third-party deps are needed on the dev box or PC-prod.
        class GdiplusScope {
        public:
            GdiplusScope() {
                Gdiplus::GdiplusStartupInput in;
                in.GdiplusVersion = 1;
                gdiplusToken_ = 0;
                ok_ = (Gdiplus::GdiplusStartup(&gdiplusToken_, &in, nullptr) == Gdiplus::Ok);
            }
            ~GdiplusScope() {
                if (ok_ && gdiplusToken_) Gdiplus::GdiplusShutdown(gdiplusToken_);
            }
            GdiplusScope(const GdiplusScope&) = delete;
            GdiplusScope& operator=(const GdiplusScope&) = delete;
            bool ok() const { return ok_; }

        private:
            ULONG_PTR gdiplusToken_ = 0;
            bool ok_ = false;
        };

        static const GdiplusScope& gdiplusScope() {
            static GdiplusScope s;
            return s;
        }

        bool loadViaGdiplus(const fs::path& path, Frame& out) {
            if (!gdiplusScope().ok()) return false;
            const std::wstring wpath(path.wstring());
            Gdiplus::Bitmap bmp(wpath.c_str(), /*useEmbeddedColorManagement*/ FALSE);
            if (bmp.GetLastStatus() != Gdiplus::Ok) return false;
            const int width = static_cast<int>(bmp.GetWidth());
            const int height = static_cast<int>(bmp.GetHeight());
            if (width <= 0 || height <= 0) return false;

            out.width = width;
            out.height = height;
            out.channels = 3;
            out.format = PixelFormat::Bgr8;
            out.stride = static_cast<std::size_t>(width) * 3u;
            out.data.resize(out.stride * static_cast<std::size_t>(height));

            Gdiplus::Rect rect(0, 0, width, height);
            Gdiplus::BitmapData data;
            if (bmp.LockBits(&rect, Gdiplus::ImageLockModeRead,
                PixelFormat24bppRGB, &data) != Gdiplus::Ok) {
                return false;
            }
            for (int y = 0; y < height; ++y) {
                const unsigned char* src = static_cast<const unsigned char*>(data.Scan0)
                    + static_cast<std::ptrdiff_t>(y) * data.Stride;
                unsigned char* dst = out.data.data() + out.stride * static_cast<std::size_t>(y);
                std::memcpy(dst, src, out.stride);
            }
            bmp.UnlockBits(&data);
            return true;
        }
#endif

        // BMP loader kept for the no-GDI+ fallback path; minimal, dependency-free.
        std::uint16_t le16(const unsigned char* p) {
            return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
        }

        std::uint32_t le32(const unsigned char* p) {
            return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
                (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
        }

        std::int32_t le32s(const unsigned char* p) { return static_cast<std::int32_t>(le32(p)); }

        bool loadBmpRaw(const fs::path& path, Frame& out) {
            std::ifstream f(path, std::ios::binary);
            if (!f) return false;

            f.seekg(0, std::ios::end);
            const auto endPos = f.tellg();
            if (endPos <= 0) return false;

            const auto size = static_cast<std::size_t>(endPos);
            f.seekg(0, std::ios::beg);
            if (size < 54) return false;

            std::vector<unsigned char> buf(size);
            f.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(size));
            if (!f) return false;

            if (buf[0] != 'B' || buf[1] != 'M') return false;

            const std::uint32_t dataOffset = le32(&buf[10]);
            const std::uint32_t headerSize = le32(&buf[14]);
            if (headerSize < 40 || size < 14u + headerSize) return false;

            const std::int32_t width = le32s(&buf[18]);
            const std::int32_t heightField = le32s(&buf[22]);
            const std::uint16_t bitsPerPixel = le16(&buf[28]);
            const std::uint32_t compression = le32(&buf[30]);

            const bool supportedDepth = (bitsPerPixel == 24 || bitsPerPixel == 32);
            if (width <= 0 || heightField == 0 || !supportedDepth || compression != 0) return false;

            const bool bottomUp = heightField > 0;
            const int height = bottomUp ? heightField : -heightField;
            const std::size_t bytesPerPixel = bitsPerPixel / 8u;

            const auto srcStride = ((static_cast<std::size_t>(width) * bytesPerPixel + 3u) / 4u) * 4u;
            const auto needed = static_cast<std::size_t>(dataOffset) + srcStride * static_cast<std::size_t>(height);
            if (needed > size) return false;

            out.width = width;
            out.height = height;
            out.channels = 3;
            out.format = PixelFormat::Bgr8;
            out.stride = static_cast<std::size_t>(width) * 3u;
            out.data.resize(out.stride * static_cast<std::size_t>(height));

            for (int y = 0; y < height; ++y) {
                const int srcRow = bottomUp ? (height - 1 - y) : y;
                const unsigned char* src = buf.data() + dataOffset + srcStride * static_cast<std::size_t>(srcRow);
                unsigned char* dst = out.data.data() + out.stride * static_cast<std::size_t>(y);

                if (bytesPerPixel == 3) {
                    std::memcpy(dst, src, out.stride);
                }
                else {
                    for (int x = 0; x < width; ++x) {
                        std::memcpy(dst + static_cast<std::size_t>(x) * 3u,
                            src + static_cast<std::size_t>(x) * 4u, 3u);
                    }
                }
            }

            return true;
        }

        bool loadBmp(const fs::path& path, Frame& out) {
#ifdef _WIN32
            if (loadViaGdiplus(path, out)) return true;
            return loadBmpRaw(path, out);
#else
            return loadBmpRaw(path, out);
#endif
        }

        struct FileEntry {
            fs::path path;
            fs::file_time_type mtime{};
            bool hasTime = false;
        };

    } // namespace

    void FileCamera::setLastErrorLocked(std::string msg) {
        lastError_ = std::move(msg);
    }

    std::size_t FileCamera::frameCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return files_.size();
    }

    std::string FileCamera::lastError() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastError_;
    }

    bool FileCamera::open(const CameraConfig& cfg) {
        std::lock_guard<std::mutex> lock(mutex_);
        closeLocked();
        lastError_.clear();

        if (cfg.filePattern.empty()) {
            setLastErrorLocked("filePattern is empty (set a path or directory of image files)");
            return false;
        }

        const fs::path root(cfg.filePattern);
        std::error_code ec;

        auto acceptExt = [](const fs::path& p) {
            auto ext = p.extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return ext == ".bmp" || ext == ".png" || ext == ".jpg" || ext == ".jpeg";
            };

        std::vector<FileEntry> entries;
        if (fs::is_regular_file(root, ec)) {
            if (acceptExt(root)) {
                std::error_code tEc;
                const auto t = fs::last_write_time(root, tEc);
                entries.push_back({ root, t, !tEc });
            }
        }
        else if (fs::is_directory(root, ec)) {
            for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
                if (!it->is_regular_file(ec)) continue;
                if (!acceptExt(it->path())) continue;
                std::error_code tEc;
                const auto t = fs::last_write_time(it->path(), tEc);
                entries.push_back({ it->path(), t, !tEc });
            }
            std::sort(entries.begin(), entries.end(),
                [](const FileEntry& a, const FileEntry& b) {
                    if (a.hasTime != b.hasTime) return a.hasTime; // entries with valid mtime first
                    if (a.hasTime && a.mtime != b.mtime) return a.mtime > b.mtime; // newest first
                    return a.path.generic_string() < b.path.generic_string();
                });
        }
        else {
            setLastErrorLocked(std::string("path does not exist or is not accessible: ") + cfg.filePattern);
            return false;
        }

        if (entries.empty()) {
            setLastErrorLocked(std::string("no image files (.bmp/.png/.jpg) found in: ") + cfg.filePattern);
            return false;
        }

        files_.reserve(entries.size());
        for (auto& e : entries) {
            files_.push_back(std::move(e.path));
        }

        std::fprintf(stderr, "[FileCamera] %zu image(s) in %s (first: %s)\n",
            files_.size(), cfg.filePattern.c_str(),
            files_.front().string().c_str());

        next_ = 0;
        frameId_ = 0;
        stopped_ = false;
        firstGrab_ = true;

        framePeriod_ = std::chrono::microseconds(0);
        if (cfg.frameRateEnabled && cfg.frameRateFps > 0.0) {
            framePeriod_ = std::chrono::microseconds(static_cast<std::int64_t>(1000000.0 / cfg.frameRateFps));
        }
        nextFrame_ = std::chrono::steady_clock::now();

        return true;
    }

    bool FileCamera::grab(Frame& out, int timeoutMs) {
        (void)timeoutMs;

        std::vector<fs::path> snapshotFiles;
        std::size_t startIdx = 0;
        std::uint64_t nextFrameId = 0;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (files_.empty() || stopped_) return false;

            if (!firstGrab_ && framePeriod_.count() > 0) {
                nextFrame_ += framePeriod_;
                const auto now = std::chrono::steady_clock::now();
                if (nextFrame_ < now) {
                    nextFrame_ = now;
                }
                if (cv_.wait_until(lock, nextFrame_, [this] { return stopped_; })) {
                    return false;
                }
            }
            else {
                nextFrame_ = std::chrono::steady_clock::now();
                firstGrab_ = false;
            }

            if (files_.empty() || stopped_) return false;
            snapshotFiles = files_;
            startIdx = next_;
            nextFrameId = frameId_;
        }

        // Perform disk I/O outside the mutex so close() never blocks waiting on disk.
        Frame frame;
        const std::size_t count = snapshotFiles.size();
        for (std::size_t attempt = 0; attempt < count; ++attempt) {
            const std::size_t idx = (startIdx + attempt) % count;
            const fs::path& candidate = snapshotFiles[idx];
            if (loadBmp(candidate, frame)) {
                frame.frameId = nextFrameId;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (stopped_) return false;
                    next_ = (idx + 1) % count;
                    frameId_ = nextFrameId + 1;
                }
                out = std::move(frame);
                return true;
            }
            std::fprintf(stderr, "[FileCamera] skipping unreadable file: %s\n",
                candidate.string().c_str());
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            setLastErrorLocked("no readable image in: " + snapshotFiles[0].parent_path().string());
        }
        return false;
    }

    void FileCamera::closeLocked() {
        stopped_ = true;
        cv_.notify_all();
        files_.clear();
        next_ = 0;
        frameId_ = 0;
        firstGrab_ = true;
        framePeriod_ = std::chrono::microseconds(0);
    }

    void FileCamera::close() {
        std::lock_guard<std::mutex> lock(mutex_);
        closeLocked();
    }

} // namespace aoi