#include "platform/TextReader.h"

#include "platform/TextLines.h"

#include <windows.h>

#include <roapi.h>
#include <robuffer.h>
#include <windows.globalization.h>
#include <windows.graphics.imaging.h>
#include <windows.media.ocr.h>
#include <windows.storage.streams.h>
#include <winstring.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <utility>
#include <vector>

namespace snag {

namespace {

constexpr int Border = 24;

using Microsoft::WRL::ComPtr;
using namespace ABI::Windows::Globalization;
using namespace ABI::Windows::Graphics::Imaging;
using namespace ABI::Windows::Media::Ocr;
using namespace ABI::Windows::Storage::Streams;

template <typename Interface>
ComPtr<Interface> factory(const wchar_t* name) {
    HSTRING_HEADER header;
    HSTRING text = nullptr;
    ComPtr<Interface> result;
    if (SUCCEEDED(WindowsCreateStringReference(name, UINT32(wcslen(name)), &header, &text)))
        RoGetActivationFactory(text, IID_PPV_ARGS(&result));
    return result;
}

ComPtr<IOcrEngine> createEngine(const ComPtr<IOcrEngineStatics>& engines) {
    ComPtr<IOcrEngine> engine;
    const auto languages = factory<ILanguageFactory>(RuntimeClass_Windows_Globalization_Language);
    ComPtr<ILanguage> english;
    HSTRING_HEADER header;
    HSTRING tag = nullptr;
    if (languages && SUCCEEDED(WindowsCreateStringReference(L"en", 2, &header, &tag)) &&
        SUCCEEDED(languages->CreateLanguage(tag, &english)))
        engines->TryCreateFromLanguage(english.Get(), &engine);
    if (!engine)
        engines->TryCreateFromUserProfileLanguages(&engine);
    return engine;
}

// One number for a pixel, 0 to 255.
struct Plane {
    int width, height;
    std::vector<float> values;
    float background;

    float at(int x, int y) const { return values[size_t(y) * size_t(width) + size_t(x)]; }
};

float greyOf(uint32_t color) {
    return 0.299f * float(color >> 16 & 255) + 0.587f * float(color >> 8 & 255) + 0.114f * float(color & 255);
}

uint32_t mostFrequent(const Pixels& picture) {
    constexpr size_t Samples = 50000;
    const size_t count = size_t(picture.width) * size_t(picture.height);
    std::vector<uint32_t> colors;
    for (size_t i = 0; i < count; i += count / Samples + 1)
        colors.push_back(picture.data[i] & 0xffffff);
    std::ranges::sort(colors);
    uint32_t best = colors[0];
    size_t most = 0;
    for (size_t from = 0, to = 0; from < colors.size(); from = to) {
        while (to < colors.size() && colors[to] == colors[from])
            ++to;
        if (to - from > most) {
            most = to - from;
            best = colors[from];
        }
    }
    return best;
}

Plane greyPlane(const Pixels& picture, uint32_t background) {
    Plane plane{picture.width, picture.height, {}, greyOf(background)};
    for (int y = 0; y < picture.height; ++y)
        for (int x = 0; x < picture.width; ++x)
            plane.values.push_back(greyOf(picture.at(x, y)));
    return plane;
}

// The largest value up to the distance before and after each.
void spread(const float* from, float* to, int count, int stride, int distance) {
    for (int i = 0; i < count; ++i) {
        float most = 0;
        for (int j = std::max(i - distance, 0); j <= std::min(i + distance, count - 1); ++j)
            most = std::max(most, from[j * stride]);
        to[i * stride] = most;
    }
}

// Black on white, whatever the colours are. Recognition takes parts of a row in different colours for separate ones and
// drops the small ones.
Plane contrastPlane(const Pixels& picture, uint32_t background) {
    Plane plane = greyPlane(picture, background);
    for (int y = 0; y < picture.height; ++y) {
        for (int x = 0; x < picture.width; ++x) {
            int most = 0;
            for (int shift = 0; shift < 24; shift += 8)
                most = std::max(most, std::abs(int(picture.at(x, y) >> shift & 255) - int(background >> shift & 255)));
            plane.values[size_t(y) * size_t(plane.width) + size_t(x)] = float(most);
        }
    }
    // Compared with the strongest nearby, about a word wide.
    std::vector<float> rows(plane.values.size()), strongest(plane.values.size());
    for (int y = 0; y < plane.height; ++y)
        spread(
            &plane.values[size_t(y) * size_t(plane.width)], &rows[size_t(y) * size_t(plane.width)], plane.width, 1, 8);
    for (int x = 0; x < plane.width; ++x)
        spread(&rows[size_t(x)], &strongest[size_t(x)], plane.height, plane.width, 4);
    for (size_t i = 0; i < plane.values.size(); ++i)
        plane.values[i] = 255 - 255 * plane.values[i] / std::max(strongest[i], 40.0f);
    plane.background = 255;
    return plane;
}

struct Mix {
    int first;
    std::array<float, 4> amounts;
};

// Catmull-Rom: which four pixels each pixel of the larger picture is made of.
std::vector<Mix> mixes(int count, double scale) {
    std::vector<Mix> result(size_t(count), Mix{});
    for (int i = 0; i < count; ++i) {
        const double place = (i + 0.5) / scale - 0.5;
        const auto t = float(place - std::floor(place));
        result[size_t(i)] = {
            int(std::floor(place)) - 1, {((-0.5f * t + 1) * t - 0.5f) * t, (1.5f * t - 2.5f) * t * t + 1,
                                            ((-1.5f * t + 2) * t + 0.5f) * t, (0.5f * t - 0.5f) * t * t}};
    }
    return result;
}

// Larger, because it reads small text badly, and with room around it.
void enlarge(const Plane& picture, const Pixels& result, double scale) {
    const int width = result.width - 2 * Border, height = result.height - 2 * Border;
    const std::vector<Mix> columns = mixes(width, scale), rows = mixes(height, scale);
    std::vector<float> wide(size_t(width) * size_t(picture.height));
    for (int y = 0; y < picture.height; ++y) {
        for (int x = 0; x < width; ++x) {
            const Mix& mix = columns[size_t(x)];
            float sum = 0;
            for (int i = 0; i < 4; ++i)
                sum += mix.amounts[size_t(i)] * picture.at(std::clamp(mix.first + i, 0, picture.width - 1), y);
            wide[size_t(y) * size_t(width) + size_t(x)] = sum;
        }
    }
    fill(result, result.box(), 0xff000000 | uint32_t(picture.background) * 0x010101);
    for (int y = 0; y < height; ++y) {
        const Mix& mix = rows[size_t(y)];
        std::array<const float*, 4> from;
        for (int i = 0; i < 4; ++i)
            from[size_t(i)] = &wide[size_t(std::clamp(mix.first + i, 0, picture.height - 1)) * size_t(width)];
        uint32_t* const out = &result.at(Border, Border + y);
        for (int x = 0; x < width; ++x) {
            const float sum = mix.amounts[0] * from[0][x] + mix.amounts[1] * from[1][x] + mix.amounts[2] * from[2][x] +
                              mix.amounts[3] * from[3][x];
            out[x] = 0xff000000 | uint32_t(std::clamp(sum + 0.5f, 0.0f, 255.0f)) * 0x010101;
        }
    }
}

ComPtr<ISoftwareBitmap> enlarged(const Plane& picture, double scale) {
    const int width = int(picture.width * scale) + 2 * Border, height = int(picture.height * scale) + 2 * Border;
    const auto buffers = factory<IBufferFactory>(RuntimeClass_Windows_Storage_Streams_Buffer);
    const auto bitmaps = factory<ISoftwareBitmapStatics>(RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap);
    const auto size = UINT32(width) * UINT32(height) * 4;
    ComPtr<IBuffer> buffer;
    ComPtr<Windows::Storage::Streams::IBufferByteAccess> access;
    ComPtr<ISoftwareBitmap> bitmap;
    BYTE* bytes = nullptr;
    if (!buffers || !bitmaps || FAILED(buffers->Create(size, &buffer)) || FAILED(buffer->put_Length(size)) ||
        FAILED(buffer.As(&access)) || FAILED(access->Buffer(&bytes)))
        return nullptr;
    enlarge(picture, {reinterpret_cast<uint32_t*>(bytes), width, height}, scale);
    bitmaps->CreateCopyFromBuffer(buffer.Get(), BitmapPixelFormat_Bgra8, width, height, &bitmap);
    return bitmap;
}

template <typename Item>
std::vector<ComPtr<Item>> itemsOf(auto* view) {
    unsigned count = 0;
    view->get_Size(&count);
    std::vector<ComPtr<Item>> items(count);
    for (unsigned i = 0; i < count; ++i)
        if (FAILED(view->GetAt(i, &items[i])))
            return {};
    return items;
}

Line wordsOf(IOcrLine* line) {
    ComPtr<ABI::Windows::Foundation::Collections::IVectorView<OcrWord*>> view;
    Line words;
    if (FAILED(line->get_Words(&view)))
        return words;
    for (const auto& item : itemsOf<IOcrWord>(view.Get())) {
        ABI::Windows::Foundation::Rect box{};
        HSTRING text = nullptr;
        if (FAILED(item->get_BoundingRect(&box)) || FAILED(item->get_Text(&text)))
            continue;
        UINT32 length = 0;
        const wchar_t* const characters = WindowsGetStringRawBuffer(text, &length);
        words.push_back({std::wstring(characters, length), box.X, box.Y, box.X + box.Width, box.Y + box.Height});
        WindowsDeleteString(text);
    }
    return words;
}

// Nothing when it cannot read at all.
std::optional<std::vector<Line>> read(const Plane& picture, double scale) {
    (void)RoInitialize(RO_INIT_MULTITHREADED);
    const auto engines = factory<IOcrEngineStatics>(RuntimeClass_Windows_Media_Ocr_OcrEngine);
    const ComPtr<IOcrEngine> engine = engines ? createEngine(engines) : nullptr;
    UINT32 largest = 0;
    if (!engine || FAILED(engines->get_MaxImageDimension(&largest)))
        return {};
    scale = std::min(scale, (largest - 2.0 * Border) / std::max(picture.width, picture.height));
    const ComPtr<ISoftwareBitmap> bitmap = enlarged(picture, scale);
    ComPtr<ABI::Windows::Foundation::IAsyncOperation<OcrResult*>> operation;
    ComPtr<IAsyncInfo> info;
    if (!bitmap || FAILED(engine->RecognizeAsync(bitmap.Get(), &operation)) || FAILED(operation.As(&info)))
        return {};
    AsyncStatus status = AsyncStatus::Started;
    while (SUCCEEDED(info->get_Status(&status)) && status == AsyncStatus::Started)
        Sleep(1);
    ComPtr<IOcrResult> result;
    ComPtr<ABI::Windows::Foundation::Collections::IVectorView<OcrLine*>> found;
    if (status != AsyncStatus::Completed || FAILED(operation->GetResults(&result)) || FAILED(result->get_Lines(&found)))
        return {};
    std::vector<Line> lines;
    for (const auto& line : itemsOf<IOcrLine>(found.Get())) {
        lines.push_back(wordsOf(line.Get()));
        for (Word& word : lines.back())
            for (double* const side : {&word.left, &word.top, &word.right, &word.bottom})
                *side = (*side - Border) / scale;
    }
    return lines;
}

} // namespace

std::optional<std::wstring> readText(const Pixels& picture) {
    const uint32_t background = mostFrequent(picture);
    const Plane grey = greyPlane(picture, background), contrast = contrastPlane(picture, background);
    // No single one reads all of a coloured picture, and more of them hardly find more.
    struct Pass {
        const Plane& plane;
        double scale;
        std::optional<std::vector<Line>> result;
    };
    std::array<Pass, 4> passes{{{contrast, 2, {}}, {grey, 2, {}}, {grey, 3, {}}, {contrast, 4, {}}}};
    std::vector<std::thread> threads;
    for (Pass& pass : passes)
        threads.emplace_back([&pass] { pass.result = read(pass.plane, pass.scale); });
    for (std::thread& thread : threads)
        thread.join();
    std::vector<std::vector<Line>> readings;
    for (Pass& pass : passes)
        if (pass.result)
            readings.push_back(std::move(*pass.result));
    if (readings.empty())
        return {};
    return joinLines(combine(readings));
}

} // namespace snag
