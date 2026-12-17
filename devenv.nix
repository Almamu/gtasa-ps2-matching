{ pkgs, ... }:

let
  # the EE is an R5900 (MIPS III + 128-bit MMI); GNU binutils' mips64el target assembles it with -march=r5900
  mipsBinutils = pkgs.pkgsCross.mips64el-linux-gnuabi64.buildPackages.binutils-unwrapped;
  # upstream wibo: nixpkgs' (0.6.14) aborts on the Cygwin-built ee-gcc executables; this is what decomp.me runs
  wibo = pkgs.stdenvNoCC.mkDerivation {
    pname = "wibo";
    version = "1.2.0";
    src = pkgs.fetchurl {
      url = "https://github.com/decompals/wibo/releases/download/1.2.0/wibo-x86_64";
      hash = "sha256-E/hqLWGPDb5nF500liU0Xqv5tGRQKVy0yQTkn2r/ha8=";
    };
    dontUnpack = true;
    installPhase = "install -Dm755 $src $out/bin/wibo";
  };
in
{
  packages = with pkgs; [
    # disc / file inspection
    _7zz
    file
    binutils
    xxd

    # assembling the disassembly back into objects, and objdump for comparing against the original
    mipsBinutils

    # runs the original Windows compilers (mwccps2.exe, ee-gcc.exe; tools/fetch-compilers.py)
    wibo
    # the native Linux ee-gcc builds are 32-bit and expect /lib/ld-linux.so.2: tools/fetch-compilers.py points them
    # at nixpkgs' 32-bit glibc (EE_GCC_GLIBC)
    patchelf

    # tools/mwcc-regalloc.py reads Metrowerks' register allocator out of mwccps2.exe running under wibo
    gdb
  ];

  # splat splits the binaries and spimdisasm (driven by splat) disassembles them with symbolic references;
  # neither is packaged in nixpkgs, so they come from PyPI (requirements.txt)
  languages.python = {
    enable = true;
    package = pkgs.python3;
    venv = {
      enable = true;
      requirements = builtins.readFile ./requirements.txt;
    };
  };

  # readelf output is localized otherwise, which breaks grepping
  env.LC_ALL = "C";
  # nixpkgs' 32-bit glibc, for the SDK's 32-bit Linux executables: the native ee-gcc builds (patched to it by
  # tools/fetch-compilers.py) and Sony's VU assembler ee-dvp-as, which tools/build.py runs through its loader
  # (`$EE_GCC_GLIBC/ld-linux.so.2 --library-path $EE_GCC_GLIBC ee-dvp-as ...`)
  env.EE_GCC_GLIBC = "${pkgs.pkgsi686Linux.glibc}/lib";
}
