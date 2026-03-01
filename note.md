# definition : 
   - espup : toolchain to install targets, compiler, linker for esp32
   - target :  riscv32imac-unknown-none-elf 
             - riscv32imafc-unknown-none-elf 
             - riscv32imc-unknown-none-elf 
            -> upstream(official) targets 
   - esup install -> install other targets : xtensa-esp32s3-espidf ,... ( unstable targets) (so, they are not listed in rustup target list)
   -> we need to define [unstable] in .cargo/config.toml and use tool chain esp to build 
   -> we need to define [toolchain] in rust-toolchain.toml to set toolchain locally


   - linker : ldproxy : link esp-idf with rust code

   build.rs : emubuild ( at build-deps) build with target : default 
