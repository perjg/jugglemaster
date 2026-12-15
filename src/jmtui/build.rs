//! Builds jmlib and jmcore with src/jmlib/CMakeLists.txt and the GL context shim in csrc, and embeds the pattern
//! library (data/library: index.json and the files it lists).

use std::env;
use std::fmt::Write;
use std::path::{Path, PathBuf};

/// Writes `library.rs` into OUT_DIR: `LIBRARY_INDEX` and `LIBRARY_FILES` (name, text), each from `include_str!`.
fn embed_library(dir: &Path) {
    let index_path = dir.join("index.json");
    let index = std::fs::read_to_string(&index_path).unwrap_or_else(|e| panic!("{}: {e}", index_path.display()));
    let files: Vec<String> = serde_json::from_str::<serde_json::Value>(&index)
        .ok()
        .and_then(|v| serde_json::from_value(v.get("files")?.clone()).ok())
        .unwrap_or_else(|| panic!("{}: no \"files\" list", index_path.display()));
    let quoted = |path: &Path| format!("{:?}", path.display().to_string());
    let mut out = format!(
        "pub const LIBRARY_INDEX: &str = include_str!({});\n",
        quoted(&index_path)
    );
    out += "pub const LIBRARY_FILES: &[(&str, &str)] = &[\n";
    for file in &files {
        assert!(
            !file.contains(['/', '\\']) && file.ends_with(".json"),
            "index.json lists {file:?}"
        );
        let _ = writeln!(out, "    ({file:?}, include_str!({})),", quoted(&dir.join(file)));
    }
    out += "];\n";
    let path = PathBuf::from(env::var("OUT_DIR").unwrap()).join("library.rs");
    std::fs::write(&path, out).unwrap_or_else(|e| panic!("{}: {e}", path.display()));
    println!("cargo:rerun-if-changed={}", dir.display());
}

fn main() {
    let manifest = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let jmlib = manifest.join("../jmlib");
    let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap();
    let macos = target_os == "macos";
    embed_library(&manifest.join("../../data/library"));

    // macOS renders with desktop GL in a legacy-profile context (GLSL 1.20), as the Mac app does;
    // elsewhere with OpenGL ES 3 through EGL.
    let mut config = cmake::Config::new(&jmlib);
    config
        .define("JMLIB_GLES", if macos { "OFF" } else { "ON" })
        .profile("Release")
        .build_target("all");
    if macos {
        config.cxxflag("-DGL_SILENCE_DEPRECATION");
    }
    let dst = config.build();
    let build = dst.join("build");
    println!("cargo:rustc-link-search=native={}", build.display());
    for config in ["Release", "Debug"] {
        println!("cargo:rustc-link-search=native={}", build.join(config).display());
    }
    println!("cargo:rustc-link-lib=static=jmlib");
    println!("cargo:rustc-link-lib=static=jmcore");

    let mut shim = cc::Build::new();
    shim.file("csrc/glctx.c").warnings(true);
    if macos {
        shim.define("GL_SILENCE_DEPRECATION", None);
    }
    shim.compile("jmtui_glctx");

    if macos {
        println!("cargo:rustc-link-lib=c++");
        println!("cargo:rustc-link-lib=framework=OpenGL");
    } else {
        println!("cargo:rustc-link-lib=stdc++");
        println!("cargo:rustc-link-lib=EGL");
        println!("cargo:rustc-link-lib=GLESv2");
    }

    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=csrc");
    println!("cargo:rerun-if-changed=../jmlib");
}
