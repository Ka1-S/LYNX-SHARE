#pragma once

// Round 193b: what a run holds of the graphics device and of memory, and a test switch that makes Direct2D refuse new
// picture pages (the 0.1.36 Windows self-test died where Direct2D could not make one: JUCE fix 732).
//
// - resourceLine(): "d2d_images=<live Direct2D images> d2d_image_mb=<their pixels> gpu_local_mb=<DXGI
//   QueryVideoMemoryInfo CurrentUsage, local> gpu_nonlocal_mb=<non-local> private_mb=<the process's private bytes>
//   gdi=<GDI objects> user=<USER objects> handles=<kernel handles>"; -1 for what this platform can't tell. The self-test
//   writes one line per block with LYNX_SELFTEST_RESOURCES=<file> (SelfTestPlan191h.inc).
// - installRefuseSwitchIfAsked(): with LYNX_TEST_MODE and LYNX_TEST_D2D_REFUSE=<file> both set (a normal start ignores
//   it), Direct2D makes no picture page while that file exists, as on a device with no memory left; each page refused is
//   counted in <file>.count ("refused=<n>"). Windows only (scripts/d2d-refuse-check.ps1).

#include <juce_core/juce_core.h>

namespace lynx::gpuprobe
{
juce::String resourceLine();
void installRefuseSwitchIfAsked();
} // namespace lynx::gpuprobe
