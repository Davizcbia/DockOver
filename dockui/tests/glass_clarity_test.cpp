// The global Liquid Glass tint transform (glass_clarity.h Apply). Does not touch the shared value, so a running Dock is
// unaffected.
#include "glass_clarity.h"

#include <cmath>
#include <cstdio>

using namespace dock;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)
static bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
static bool Same(const GlassParameters& a, const GlassParameters& b) {
    return Near(a.frost, b.frost) && Near(a.blurSpread, b.blurSpread) && Near(a.density, b.density) &&
           Near(a.refraction, b.refraction) && Near(a.dispersion, b.dispersion) && Near(a.saturation, b.saturation) &&
           Near(a.tintR, b.tintR) && Near(a.tintG, b.tintG) && Near(a.tintB, b.tintB) && Near(a.tintStrength, b.tintStrength);
}

int main() {
    const GlassParameters base = GlassSurfaceDefault(GlassSurface::Dock);

    // 0 is the tuned glass, untouched.
    { GlassParameters p = base; glassclarity::Apply(p, 0.f); CHECK(Same(p, base)); }

    // 1 is the tinted end: fully frosted, widest blur, full body, a 40 % neutral veil, little refraction.
    { GlassParameters p = base; p.tintStrength = 0.f; p.dark = true; glassclarity::Apply(p, 1.f);
      CHECK(Near(p.frost, 1.f) && Near(p.blurSpread, 1.f) && Near(p.density, 1.f) && Near(p.dispersion, 0.f));
      CHECK(Near(p.refraction, base.refraction * 0.3f));
      CHECK(Near(p.tintStrength, 1.6f) && Near(p.tintR, 0.20f) && Near(p.tintB, 0.21f));
      CHECK(p.saturation <= 1.f + 1e-4f); }

    // Light glass veils toward white.
    { GlassParameters p = base; p.tintStrength = 0.f; p.dark = false; glassclarity::Apply(p, 1.f);
      CHECK(Near(p.tintR, 0.97f) && Near(p.tintG, 0.97f) && Near(p.tintB, 0.97f)); }

    // Halfway is between the two, and monotonic.
    { GlassParameters lo = base, mid = base, hi = base; lo.frost = mid.frost = hi.frost = 0.3f;
      glassclarity::Apply(lo, 0.25f); glassclarity::Apply(mid, 0.5f); glassclarity::Apply(hi, 0.75f);
      CHECK(lo.frost < mid.frost && mid.frost < hi.frost && Near(mid.frost, 0.65f)); }

    // A surface's own tint is kept in proportion: a red tint at strength 0.4 stays partly red.
    { GlassParameters p = base; p.dark = true; p.tintR = 1.f; p.tintG = 0.f; p.tintB = 0.f; p.tintStrength = 0.4f;
      glassclarity::Apply(p, 1.f);
      CHECK(Near(p.tintStrength, 1.6f) && p.tintR > p.tintG && Near(p.tintR, (1.f * 0.4f + 0.2f * 1.2f) / 1.6f)); }

    // Clear lenses stay clear: no body (backdrop blur, pressed thumbs) or Reduce Transparency.
    { GlassParameters p = base; p.bodyTone = 0.f; GlassParameters q = p; glassclarity::Apply(p, 1.f); CHECK(Same(p, q)); }
    { GlassParameters p = ControlLensGlass(24.f); GlassParameters q = p; glassclarity::Apply(p, 1.f); CHECK(Same(p, q)); }
    { GlassParameters p = base; p.reducedTransparency = true; GlassParameters q = p; glassclarity::Apply(p, 1.f); CHECK(Same(p, q)); }

    // The Settings shader: sidebar and capsules read the veil from tint.r; the standard shape uses the production veil.
    { GlassParameters p = base; p.settingsShape = SettingsGlassShape::Sidebar; p.tintR = 0.2f; p.tintStrength = 0.f;
      glassclarity::Apply(p, 1.f, true); CHECK(Near(p.tintR, 1.f) && Near(p.tintStrength, 0.f)); }
    { GlassParameters p = base; p.settingsShape = SettingsGlassShape::Standard; p.tintStrength = 0.f;
      glassclarity::Apply(p, 1.f, true); CHECK(Near(p.tintStrength, 1.6f)); }

    // Out-of-range input is clamped.
    { GlassParameters a = base, b = base; glassclarity::Apply(a, 7.f); glassclarity::Apply(b, 1.f); CHECK(Same(a, b)); }
    { GlassParameters a = base; glassclarity::Apply(a, -3.f); CHECK(Same(a, base)); }

    std::puts(failures ? "glass clarity: FAILED" : "glass clarity: all checks passed");
    return failures ? 1 : 0;
}
