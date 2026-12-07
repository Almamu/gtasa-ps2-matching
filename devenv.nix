{ pkgs, ... }:

let
  # the EE is an R5900 (MIPS III + 128-bit MMI); GNU binutils' mips64el target assembles it with -march=r5900
  mipsBinutils = pkgs.pkgsCross.mips64el-linux-gnuabi64.buildPackages.binutils-unwrapped;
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

    # runs the original Windows Metrowerks compilers (mwccps2.exe, tools/fetch-compilers.py)
    wibo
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
}
