use std::env;
use std::path::{Path, PathBuf};

const AVX_SOURCES: &[&str] = &[
    "prysm-develop/crypto/bls/blst/avxbridge/bridge.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_aggregate_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_blst_hash_to_field.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_blst_map_to_isogenous_e2.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_compat_ops.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e1_2x_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e1_4x_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e1batch_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e1ops_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e2_2x_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e2_4x_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e2batch_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_e2ops_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp12_2x_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp12_4x2_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp12_8x1_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp12_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp12_tower.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp_2x2_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp_4x2_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp_8x1_avx.c",
    "prysm-develop/crypto/bls/blst/avxbridge/src_fp_avx_utils.c",
];

fn default_avxpos_root(manifest_dir: &Path) -> PathBuf {
    manifest_dir
        .ancestors()
        .nth(3)
        .expect("avxpos_backend must remain below integrations/lighthouse")
        .to_path_buf()
}

fn main() {
    let manifest_dir = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let root = env::var_os("AVXPOS_ROOT")
        .map(PathBuf::from)
        .unwrap_or_else(|| default_avxpos_root(&manifest_dir));

    if !root.join("src/aggregate_avx.c").is_file() {
        panic!(
            "AVXPoS source tree not found at {} (set AVXPOS_ROOT)",
            root.display()
        );
    }

    let mut build = cc::Build::new();
    build
        .include(root.join("bindings"))
        .include(root.join("src"))
        .include(root.join("src_blst"))
        .include(root.join("prysm-develop/crypto/bls/blst/avxbridge"))
        .file(manifest_dir.join("src/lighthouse_bridge.c"))
        .flag_if_supported("-O3")
        .flag_if_supported("-fomit-frame-pointer")
        .flag_if_supported("-m64")
        .flag_if_supported("-mbmi2")
        .flag_if_supported("-fwrapv")
        .flag_if_supported("-march=native")
        .flag_if_supported("-mtune=native")
        .flag_if_supported("-w")
        .warnings(false);

    for source in AVX_SOURCES {
        build.file(root.join(source));
        println!("cargo:rerun-if-changed={}", root.join(source).display());
    }
    println!(
        "cargo:rerun-if-changed={}",
        manifest_dir.join("src/lighthouse_bridge.c").display()
    );
    println!("cargo:rerun-if-env-changed=AVXPOS_ROOT");

    build.compile("avxpos_lighthouse");
}
