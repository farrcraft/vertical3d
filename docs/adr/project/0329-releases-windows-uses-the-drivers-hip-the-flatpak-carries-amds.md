# ADR-0329: Releases: Windows uses the driver's HIP, the Flatpak carries AMD's

**Status**: accepted
**Date**: 2026-12-22
**Tags**: releases, offline
**Documented in**: [offline/Devices.md](../../offline/Devices.md#the-hip-runtime)

## Context

moya's HIP library needs AMD's HIP runtime, which a user's machine may hold in version 7, in
version 6 or not at all. On Windows the runtime comes with the GPU driver, and no driver gives an
RDNA 2 GPU version 7. AMD's Windows runtime links closed libraries whose licence bars open-source
terms, and AMD's guidelines tell applications not to distribute it. A release signed through
SignPath may hold no proprietary component but a system library. On Linux AMD publishes the
runtime's source, and a Flatpak's sandbox hides whatever ROCm the machine has.

## Decision

On Windows a release holds no HIP runtime. It loads the driver's HIP 7, or else the driver's
HIP 6. Its kernels are compiled for each RDNA 2, 3 and 4 GPU by name, so that HIP 6 loads them and
HIP RT traces in hardware. The Flatpak carries AMD's Linux runtime.

## Alternatives

### The Windows release carries AMD's runtime
- **For**: Every user runs the version moya was tested with, whatever the driver's age. OIDN
  denoises on every GPU. llama.cpp and Ollama ship the runtime this way.
- **Against**: The runtime's closed parts break SignPath's terms, and AMD has not said that an
  application may distribute it. The download grows by about 34 MB.
- **Rejected because**: The release could not be signed, and its right to hold the file is in doubt.

### The Windows release asks for a driver with HIP 7
- **For**: One runtime to test on Windows, one generic code object for each RDNA generation, and
  OIDN on every GPU that renders.
- **Against**: No driver gives an RDNA 2 GPU that runtime, so those GPUs would never render.
- **Rejected because**: It leaves out a whole generation of GPUs, the one a release is checked on
  included.

### The Flatpak uses the machine's ROCm
- **For**: The Flatpak stays smaller, and the runtime is the one the user keeps up to date.
- **Against**: The sandbox does not show the machine's libraries, and few desktops have ROCm.
- **Rejected because**: Nearly every user of the Flatpak would render on the CPU.

## Consequences

- **Gains**:
  - The Windows release holds no file of AMD's runtime, so its licences and its signature stand.
  - A GPU renders with the driver it has, whether that holds HIP 7 or HIP 6.
  - The Flatpak renders with the runtime it was built with.
- **Costs**:
  - A change to the HIP back end is tested on two versions of the runtime.
  - Under HIP 6, OIDN denoises on the CPU, since its HIP device loads HIP 7 alone.
  - HIP RT traces on RDNA 4 from HIP 6.4, so an RDNA 4 GPU whose driver has an older one renders on
    the CPU until the driver is updated.
  - Seventeen code objects serve the three generations where three generic targets would.
  - A GPU newer than the release renders on the CPU, since no kernel names it.
  - A driver may change or drop the runtime a release relies on.
  - The Flatpak follows AMD's runtime releases, and grows by their size.
- **Revisit when**: AMD allows applications to distribute its Windows runtime under an open-source
  licence, or its drivers give RDNA 2 the HIP 7 runtime.
