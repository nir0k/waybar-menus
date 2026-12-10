#pragma once

// Colour roles of the built-in palettes, generated from their definitions.

#include <array>
#include <optional>

namespace ui {

/// Colour roles of one variant of a palette, as 0xRRGGBB.
struct PaletteRoles {
    unsigned primary, onPrimary, primaryContainer, background, surface, surfaceContainerHighest, outline, outlineVariant, onSurface, onSurfaceVariant;
};

/// One built-in palette; a variant it does not have is empty.
struct Palette {
    const char *id;
    const char *title;
    std::optional<PaletteRoles> light;
    std::optional<PaletteRoles> dark;
};

/// All palettes, the default first.
inline constexpr std::array<Palette, 4> kPalettes{{
    {"warm", "Warm",
     PaletteRoles{0xc2410c, 0xffffff, 0xf6e4dd, 0xfaf8f6, 0xffffff, 0xeeeae7, 0xbdb6af, 0xeeeae7, 0x18181b, 0x5d5d5f},
     PaletteRoles{0xfb923c, 0x1c1917, 0x49392e, 0x191e24, 0x1d232a, 0x2a323b, 0x55606c, 0x2a323b, 0xecf9ff, 0xaeb9bf}},
    {"github", "GitHub",
     PaletteRoles{0x0969da, 0xffffff, 0xd3e4f8, 0xf6f8fa, 0xffffff, 0xeaeef2, 0x8c959f, 0xd0d7de, 0x1f2328, 0x626569},
     PaletteRoles{0x2f81f7, 0xffffff, 0x1a2d48, 0x0d1117, 0x161b22, 0x21262d, 0x6e7681, 0x21262d, 0xe6edf3, 0xa8aeb4}},
    {"github-dimmed", "GitHub Dimmed",
     std::nullopt,
     PaletteRoles{0x539bf5, 0x22272e, 0x34465c, 0x22272e, 0x2d333b, 0x373e47, 0x768390, 0x373e47, 0xadbac7, 0x87929d}},
    {"monokai", "Monokai",
     std::nullopt,
     PaletteRoles{0xfd971f, 0x272822, 0x4e3c21, 0x1e1f1c, 0x272822, 0x414339, 0x75715e, 0x414339, 0xf8f8f2, 0xb9bab4}},
}};

}  // namespace ui
