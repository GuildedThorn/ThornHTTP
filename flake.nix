{
  description = "ThornHTTP - portable C99 HTTP/1.1 client built on ThornLib";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    # No filesystem paths: the dependency is pinned by its flake URL.
    # For local development override it with
    #   nix develop --override-input thornlib path:../ThornLib
    thornlib.url = "github:GuildedThorn/ThornLib";
    thornlib.inputs.nixpkgs.follows = "nixpkgs";
  };

  outputs =
    {
      self,
      nixpkgs,
      thornlib,
    }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];

      forAllSystems = f: nixpkgs.lib.genAttrs systems (system: f (import nixpkgs { inherit system; }));
    in
    {
      devShells = forAllSystems (
        pkgs:
        let
          thornlibPkg = thornlib.packages.${pkgs.stdenv.hostPlatform.system}.default;
        in
        {
          default = pkgs.mkShell {
            packages =
              with pkgs;
              [
                cmake
                ninja
                gcc
                clang
                clang-tools
                pkg-config
                doxygen
                openssl
              ]
              ++ pkgs.lib.optionals pkgs.stdenv.isLinux [
                gdb
                valgrind
              ];
            shellHook = ''
              export CMAKE_PREFIX_PATH="${thornlibPkg}''${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
            '';
          };
        }
      );

      packages = forAllSystems (
        pkgs:
        let
          thornlibPkg = thornlib.packages.${pkgs.stdenv.hostPlatform.system}.default;
        in
        {
          default = pkgs.stdenv.mkDerivation {
            pname = "thornhttp";
            version = "0.1.0";
            src = pkgs.lib.cleanSource ./.;
            nativeBuildInputs = [
              pkgs.cmake
              pkgs.ninja
              pkgs.pkg-config
            ];
            buildInputs = [ thornlibPkg pkgs.openssl ];
            propagatedBuildInputs = [ thornlibPkg ];
            cmakeFlags = [
              "-DTHORNHTTP_BUILD_TESTS=OFF"
              "-DTHORNHTTP_BUILD_EXAMPLES=OFF"
              "-DTHORNHTTP_WARNINGS_AS_ERRORS=ON"
              "-DTHORNHTTP_ENABLE_TLS=ON"
            ];
            meta = {
              description = "Portable C99 HTTP/1.1 client built on ThornLib";
              license = pkgs.lib.licenses.gpl3Only;
            };
          };
        }
      );
    };
}
