#include "ui/image_cache.hpp"

#include <algorithm>
#include <pthread.h>
#include <vector>

#include "channels/http.hpp"

namespace channels_switch {
namespace {

// In applet mode, Borealis asks for only 2 network sessions. One worker leaves one for the player.
constexpr int kWorkersApplication = 3;
constexpr int kWorkersApplet = 1;
// The most textures to keep. A guide logo at 120x90 uses about 43 KB of GPU memory.
constexpr size_t kMaxTextures = 400;
// A texture that no view used for this time can go.
constexpr brls::Time kKeepUnusedUs = 3 * 1000 * 1000;
// The most downloads that wait. When the user scrolls fast, the oldest requests are no longer visible.
constexpr size_t kMaxQueue = 48;

}  // namespace

ImageCache& ImageCache::instance()
{
    // The cache is never deleted. Its workers stop when the app exits.
    static ImageCache* cache = new ImageCache();
    return *cache;
}

ImageCache::ImageCache()
{
    // pthreads, as Borealis and Switchfin use on the Switch. The main thread did not come back from
    // std::thread on the Switch.
    int count = brls::Application::getPlatform()->isApplicationMode() ? kWorkersApplication : kWorkersApplet;
    for (int i = 0; i < count; i++) {
        pthread_t thread;
        if (pthread_create(&thread, nullptr, &ImageCache::workerEntry, this) == 0) {
            workers.push_back(thread);
        } else {
            brls::Logger::error("Cannot start an image worker");
        }
    }
    brls::Application::getExitEvent()->subscribe([this]() { shutdown(); });
}

void ImageCache::shutdown()
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
    }
    wake.notify_all();
    for (pthread_t thread : workers) {
        pthread_join(thread, nullptr);
    }
    workers.clear();
    brls::Logger::info("Image workers stopped");
}

std::string ImageCache::sized(const std::string& url, int width, int height)
{
    if (url.empty()) {
        return url;
    }
    std::string result = url;
    if (result.rfind("https://tmsimg.fancybits.co/", 0) == 0) {
        result.replace(0, 5, "http");
    }
    if (result.find("tmsimg.fancybits.co/") == std::string::npos) {
        return result;
    }
    size_t query = result.find('?');
    if (query != std::string::npos) {
        result.erase(query);
    }
    return result + "?w=" + std::to_string(width) + "&h=" + std::to_string(height);
}

void ImageCache::setPaused(bool value)
{
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (paused == value) {
            return;
        }
        paused = value;
    }
    if (!value) {
        wake.notify_all();
    }
}

int ImageCache::texture(const std::string& url)
{
    if (url.empty()) {
        return 0;
    }
    brls::Time now = brls::getCPUTimeUsec();
    auto it = entries.find(url);
    if (it != entries.end()) {
        it->second.lastUse = now;
        return it->second.state == State::Ready ? it->second.texture : 0;
    }

    entries[url].lastUse = now;
    {
        std::lock_guard<std::mutex> lock(mutex);
        queue.push_back(url);
        while (queue.size() > kMaxQueue) {
            // Forget the oldest request. The next texture() call for it starts it again.
            entries.erase(queue.front());
            queue.pop_front();
        }
    }
    wake.notify_one();
    return 0;
}

void* ImageCache::workerEntry(void* self)
{
    static_cast<ImageCache*>(self)->worker();
    return nullptr;
}

void ImageCache::worker()
{
    channels::CurlTransport transport;
    // An image is small. A slow download must not hold a network session for long.
    transport.connect_timeout_seconds = 5;
    transport.timeout_seconds = 15;
    transport.cancel = &stopping;
    while (true) {
        std::string url;
        {
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait(lock, [this]() { return stopping || (!queue.empty() && !paused); });
            if (stopping) {
                return;
            }
            // The newest request first: it is most probably on the screen.
            url = queue.back();
            queue.pop_back();
        }

        auto body = std::make_shared<std::string>();
        try {
            auto response = transport.get(url);
            if (response.status >= 200 && response.status < 300) {
                *body = std::move(response.body);
            }
        } catch (const std::exception& error) {
            if (stopping) {
                return;
            }
            brls::Logger::warning("Image {}: {}", url, error.what());
        }
        if (stopping) {
            return;
        }

        brls::sync([this, url, body]() {
            auto it = entries.find(url);
            if (it == entries.end()) {
                return;
            }
            int texture = 0;
            if (!body->empty()) {
                texture = nvgCreateImageMem(brls::Application::getNVGContext(), 0,
                                            (unsigned char*)body->data(), (int)body->size());
            }
            it->second.texture = texture;
            it->second.state = texture ? State::Ready : State::Failed;
            evict();
        });
    }
}

void ImageCache::evict()
{
    size_t ready = 0;
    for (const auto& [url, entry] : entries) {
        ready += entry.state == State::Ready ? 1 : 0;
    }
    if (ready <= kMaxTextures) {
        return;
    }

    // Delete the textures that were used least recently, but none that a view used just now.
    std::vector<std::pair<brls::Time, std::string>> candidates;
    brls::Time now = brls::getCPUTimeUsec();
    for (const auto& [url, entry] : entries) {
        if (entry.state == State::Ready && now - entry.lastUse > kKeepUnusedUs) {
            candidates.emplace_back(entry.lastUse, url);
        }
    }
    std::sort(candidates.begin(), candidates.end());
    auto* vg = brls::Application::getNVGContext();
    for (const auto& [lastUse, url] : candidates) {
        if (ready <= kMaxTextures) {
            break;
        }
        nvgDeleteImage(vg, entries[url].texture);
        entries.erase(url);
        ready--;
    }
}

RemoteImage::RemoteImage()
{
    this->setFocusable(false);
    this->registerStringXMLAttribute("fit", [this](std::string value) { this->setContain(value == "contain"); });
}

void RemoteImage::setUrl(const std::string& value) { url = value; }

void RemoteImage::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                       brls::FrameContext* ctx)
{
    int texture = ImageCache::instance().texture(url);
    if (texture && contain) {
        drawImageContain(vg, texture, x, y, width, height, getAlpha());
    } else if (texture) {
        drawImageCover(vg, texture, x, y, width, height, cornerRadius, getAlpha());
    }
}

void drawImageCover(NVGcontext* vg, int texture, float x, float y, float width, float height, float radius,
                    float alpha)
{
    int imageWidth = 0, imageHeight = 0;
    nvgImageSize(vg, texture, &imageWidth, &imageHeight);
    if (imageWidth <= 0 || imageHeight <= 0) {
        return;
    }
    float scale = std::max(width / imageWidth, height / imageHeight);
    float drawWidth = imageWidth * scale;
    float drawHeight = imageHeight * scale;
    float drawX = x + (width - drawWidth) / 2;
    float drawY = y + (height - drawHeight) / 2;
    NVGpaint paint = nvgImagePattern(vg, drawX, drawY, drawWidth, drawHeight, 0, texture, alpha);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, radius);
    nvgFillPaint(vg, paint);
    nvgFill(vg);
}

void drawImageContain(NVGcontext* vg, int texture, float x, float y, float width, float height, float alpha)
{
    int imageWidth = 0, imageHeight = 0;
    nvgImageSize(vg, texture, &imageWidth, &imageHeight);
    if (imageWidth <= 0 || imageHeight <= 0) {
        return;
    }
    float scale = std::min(width / imageWidth, height / imageHeight);
    float drawWidth = imageWidth * scale;
    float drawHeight = imageHeight * scale;
    float drawX = x + (width - drawWidth) / 2;
    float drawY = y + (height - drawHeight) / 2;
    NVGpaint paint = nvgImagePattern(vg, drawX, drawY, drawWidth, drawHeight, 0, texture, alpha);
    nvgBeginPath(vg);
    nvgRect(vg, drawX, drawY, drawWidth, drawHeight);
    nvgFillPaint(vg, paint);
    nvgFill(vg);
}

}  // namespace channels_switch
