#include "display_bmp_loader.hpp"
#include "display_bmp.hpp"
#include "inkplate_display.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <etl/array.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageLoader";

constexpr etl::array colors{
    DisplayColor::Black,
    DisplayColor::White,
    DisplayColor::Green,
    DisplayColor::Blue,
    DisplayColor::Red,
    DisplayColor::Yellow,
    DisplayColor::Orange,
};

static_assert(colors.size() == photo_palette.size(), "Photo palette must match display colors");

} // namespace

bool display_bmp(
    const char* path,
    const char* note,
    SDCardManager& sd_card_manager,
    InkplateDisplay& display)
{
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot load %s: SD unavailable", path);
        return false;
    }

    const auto load_start_milliseconds = millis();

    FsFile file = sd_card_manager.get_filesystem().open(path, O_RDONLY);
    if (!file)
    {
        ESP_LOGE(tag, "cannot open %s", path);
        return false;
    }

    etl::array<std::uint8_t, bmp_header_size> header{};
    if (file.read(header.data(), header.size()) != static_cast<int>(header.size()) ||
        !is_valid_display_bmp_header({header.data(), header.size()}, file.size()))
    {
        ESP_LOGE(tag, "unsupported/truncated display BMP: %s", path);
        file.close();
        return false;
    }

    display.clear();

    etl::array<std::uint8_t, bmp_row_size> row{};
    for (std::size_t row_index = 0; row_index < photo_height_px; ++row_index)
    {
        if (file.read(row.data(), row.size()) != static_cast<int>(row.size()))
        {
            ESP_LOGE(tag, "short BMP read at row %u: %s", static_cast<unsigned>(row_index), path);
            file.close();
            return false;
        }

        const auto y = static_cast<int>(photo_height_px - 1 - row_index);

        for (std::size_t x = 0; x < photo_width_px; ++x)
        {
            const auto offset = x * bmp_bytes_per_pixel;
            const auto color = photo_color_index(row[offset + 2], row[offset + 1], row[offset]);

            if (!color)
            {
                ESP_LOGE(
                    tag,
                    "BMP is not display-ready (x=%u y=%d): %s",
                    static_cast<unsigned>(x),
                    y,
                    path);

                file.close();

                return false;
            }
            if (!display.draw_pixel(static_cast<int>(x), y, colors[*color]))
            {
                ESP_LOGE(tag, "cannot populate display framebuffer: %s", path);

                file.close();

                return false;
            }
        }
    }
    if (!file.close())
    {
        ESP_LOGE(tag, "BMP close failed: %s", path);
        return false;
    }

    ESP_LOGI(
        tag,
        "loaded %s (%u bytes, %ux%u) in %lu ms; no dithering",
        path,
        static_cast<unsigned>(display_bmp_size),
        static_cast<unsigned>(photo_width_px),
        static_cast<unsigned>(photo_height_px),
        millis() - load_start_milliseconds);

    if (note[0] != '\0')
    {
        display.draw_note(note);
    }

    const auto refresh_start_milliseconds = millis();

    display.refresh();

    ESP_LOGI(tag, "photo refresh completed in %lu ms", millis() - refresh_start_milliseconds);

    return true;
}

} // namespace memento
