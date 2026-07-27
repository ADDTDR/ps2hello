# PS2 hello world 

An advanced "Hello World" application running on the PlayStation 2.

## From Yellow Square to Fluid Mechanics

This project started as a simple "Hello World" text box on a basic yellow rectangle. To make it more interesting, it was expanded into a real-time 3D Warped Perlin Noise plasma animation background. 

 This code probaly does not use the PS2's specialized VU0 and VU1 hardware vector units. Because calculating procedural math on a large canvas causes severe performance impact, the noise is generated on a smaller canvas scale and stretched horizontally using drawing spans to prevent slowdowns.


## Technical Specifications 🛠️
* **Resolution Pipeline**: Procedural 3D noise is calculated across a highly dense 96x96 mathematical grid, which the Graphics Synthesizer (GS) seamlessly interpolates into a 320x320 display zone using high-speed filled rectangle spans.
* **FPU Acceleration**: Utilizes the Emotion Engine's native **Coprocessor 1 (COP1) Hardware Floating-Point Unit** via explicitly applied compiler optimization flags, completely bypassing slow software emulation subroutines (`__addsf3`/`__mulsf3`).
* **Frame Cadence**: Fully locked at a smooth, stable **60 FPS** on real retail hardware and major emulation layers (PCSX2).
* **Memory Constraints**: Cache-aligned DMA structures built explicitly inside local scratchpad scopes to prevent bus saturation.

---

## How to Compile with Docker 🐳

### Single-Command Build
Run this block inside your root repository directory to compile the binary instantly using the official `ps2dev` container image:

```bash 
docker run --rm -v \$(pwd):/src -w /src \
  -e PS2DEV=/usr/local/ps2dev \
  -e PS2SDK=/usr/local/ps2dev/ps2sdk \
  -e PATH="/usr/local/ps2dev/bin:/usr/local/ps2dev/ee/bin:/usr/local/ps2dev/iop/bin:/usr/local/ps2dev/dvp/bin:/usr/local/ps2dev/ps2sdk/bin:/usr/bin:/bin" \
  --entrypoint /bin/sh ps2dev/ps2dev:latest -c "mips64r5900el-ps2-elf-gcc -O2 -mhard-float -D_EE -I\$PS2SDK/ee/include -I\$PS2SDK/common/include -L\$PS2SDK/ee/lib main.c -o hello.elf -lkernel -ldraw -lgraph -ldma -ldebug -lm"
```

### Interactive Container Build
If you prefer working interactively inside the container sandbox env:

```bash
docker run -it --rm -v \$(pwd):/src -w /src --entrypoint /bin/sh ps2dev/ps2dev:latest
```

Once inside the container shell, initialize your environmental variables and trigger the compiler:

```bash
export PS2DEV=/usr/local/ps2dev
export PS2SDK=\$PS2DEV/ps2sdk
export PATH=\(PATH:\)PS2DEV/bin:\(PS2DEV/ee/bin:\)PS2DEV/iop/bin:\(PS2DEV/dvp/bin:\)PS2SDK/bin

mips64r5900el-ps2-elf-gcc -O2 -mhard-float -D_EE -I\$PS2SDK/ee/include -I\(PS2SDK/common/include -L\)PS2SDK/ee/lib main.c -o hello.elf -lkernel -ldraw -lgraph -ldma -ldebug -lm
```

---

## Native Makefile Build 🏗️

For setups running a localized toolchain build directly, the workspace targets are automated using this standardized configuration:

```make
EE_BIN  = hello.elf
EE_OBJS = main.o
EE_LIBS = -ldraw -lgraph -ldma -ldebug -lm

# Force the compiler to bypass software emulation and generate hardware FPU (COP1) instructions
EE_CFLAGS += -mhard-float

include \$(PS2DEV)/ps2sdk/samples/Makefile.pref
include \$(PS2DEV)/ps2sdk/samples/Makefile.eeglobal
```

To clear cache allocations and build the application cleanly, run:
```bash
make clean
make
```
