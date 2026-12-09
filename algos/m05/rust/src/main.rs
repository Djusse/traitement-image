//! traitimg-m05-rs — Lot M05 : convolution et filtres linéaires (version Rust).
//!
//! Même contrat et mêmes résultats (à l'octet près) que la version C :
//!   traitimg-m05-rs <algo_id> --in <img> --out <dossier> [--param nom=valeur]...
//!   traitimg-m05-rs --list | --help | selftest
//!
//! stdout ne contient qu'UNE ligne JSON ; tout le reste va sur stderr.

mod algos;
mod conv;
mod gauss;
#[allow(dead_code)] // copie conforme du code de référence (get_border non utilisé)
mod imgio;
mod params;
mod plane;

use algos::{Algo, Kind, ALGOS};
use imgio::Image;
use params::Params;
use plane::Plane;
use std::time::Instant;

/// Le manifeste est lu à la compilation depuis algos/m05/manifest.json
/// (source unique de vérité, comme pour la version C).
const MANIFEST_JSON: &str = include_str!("../../manifest.json");

fn json_escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    for c in s.chars() {
        match c {
            '"' => out.push_str("\\\""),
            '\\' => out.push_str("\\\\"),
            '\n' => out.push_str("\\n"),
            '\t' => out.push_str("\\t"),
            c if (c as u32) < 0x20 => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out
}

fn fail(code: i32, msg: &str) -> i32 {
    eprintln!("traitimg-m05-rs: error {}: {}", code, msg);
    println!("{{\"status\":\"error\",\"code\":{},\"message\":\"{}\"}}", code, json_escape(msg));
    code
}

fn usage(prog: &str) -> String {
    let ids: Vec<&str> = ALGOS.iter().map(|a| a.id).collect();
    format!(
        "Usage: {p} <algo_id> --in <image.pgm|.ppm> --out <dossier> [--param nom=valeur]...\n\
         \x20      {p} --list      (manifeste JSON)\n\
         \x20      {p} --help\n\
         \x20      {p} selftest    (auto-tests, résumé sur stderr)\n\
         \nAlgorithmes : {}\n\
         Les images RVB sont converties en gris (BT.601) avant filtrage,\n\
         sauf filter_rgb qui filtre chaque canal et produit result.ppm.",
        ids.join(" "),
        p = prog
    )
}

// ------------------------------------------------------------------
// Auto-tests
// ------------------------------------------------------------------

fn selftest_imgio() -> i32 {
    let mut fails = 0;
    let base = std::env::var("TMPDIR").ok().filter(|s| !s.is_empty()).unwrap_or_else(|| "/tmp".into());
    let dir = format!("{}/traitimg-m05-rs-{}", base, std::process::id());
    if std::fs::create_dir_all(&dir).is_err() {
        return algos::check(false, "imgio: création d'un dossier temporaire");
    }
    for c in [1usize, 3] {
        let path = format!("{}/rt.{}", dir, if c == 1 { "pgm" } else { "ppm" });
        let mut a = Image::new(7, 5, c);
        for i in 0..7 * 5 * c {
            a.px[i] = (i * 37 % 256) as u8;
        }
        let b = a.write(&path).and_then(|_| Image::read(&path));
        let kind = if c == 1 { "gris" } else { "couleur" };
        fails += algos::check(
            matches!(&b, Ok(b) if b.w == 7 && b.h == 5 && b.c == c),
            &format!("imgio: dimensions après round-trip ({})", kind),
        );
        fails += algos::check(
            matches!(&b, Ok(b) if b.px == a.px),
            &format!("imgio: pixels identiques après round-trip ({})", kind),
        );
        let _ = std::fs::remove_file(&path);
    }
    let _ = std::fs::remove_dir(&dir);

    let mut rgb = Image::new(1, 1, 3);
    rgb.px.copy_from_slice(&[100, 150, 200]);
    let mut p = Plane::from_image(&rgb);
    fails += algos::check(p.d[0] == 0.299 * 100.0 + 0.587 * 150.0 + 0.114 * 200.0, "plane: conversion RVB -> gris BT.601");
    p.d[0] = 300.0;
    fails += algos::check(p.to_image().px[0] == 255, "plane: clamp à 255");
    p.d[0] = 12.5;
    fails += algos::check(p.to_image().px[0] == 13, "plane: arrondi demi vers le haut");
    fails
}

fn run_selftest() -> i32 {
    eprintln!("selftest traitimg-m05-rs");
    let mut fails = selftest_imgio();
    for a in ALGOS {
        eprintln!("- {}", a.id);
        fails += (a.selftest)();
    }
    eprintln!("selftest: {} ({} échec(s))", if fails > 0 { "ÉCHEC" } else { "OK" }, fails);
    if fails > 0 { 1 } else { 0 }
}

// ------------------------------------------------------------------
// Exécution d'un algorithme
// ------------------------------------------------------------------

fn run(algo: &Algo, ps: &mut Params, in_path: &str, out_dir: &str, t0: Instant) -> i32 {
    // 1) validation des paramètres avant toute lecture
    let valid = match algo.kind {
        Kind::Gray(f) => f(ps, None).map(|_| ()),
        Kind::Rgb(f) => f(ps, None).map(|_| ()),
    }
    .and_then(|_| ps.check_unused());
    if let Err(code) = valid {
        return fail(code, &ps.err);
    }

    // 2) lecture de l'image
    let im = match Image::read(in_path) {
        Ok(im) => im,
        Err(_) => return fail(3, &format!("cannot read {}", in_path)),
    };

    // 3) calcul
    let (out, file) = match algo.kind {
        Kind::Gray(f) => match f(ps, Some(&Plane::from_image(&im))) {
            Ok(Some(p)) => (p.to_image(), "result.pgm"),
            Ok(None) => return fail(5, "algorithm failed"),
            Err(code) => return fail(code, &ps.err),
        },
        Kind::Rgb(f) => {
            if im.c != 3 {
                return fail(4, &format!("algorithm '{}' needs a color (PPM) image", algo.id));
            }
            match f(ps, Some(&im)) {
                Ok(Some(o)) => (o, "result.ppm"),
                Ok(None) => return fail(5, "algorithm failed"),
                Err(code) => return fail(code, &ps.err),
            }
        }
    };

    // 4) écriture dans --out uniquement
    if std::fs::create_dir_all(out_dir).is_err() {
        return fail(5, &format!("cannot create {}", out_dir));
    }
    let path = format!("{}/{}", out_dir, file);
    if out.write(&path).is_err() {
        return fail(5, &format!("cannot write {}", path));
    }
    println!(
        "{{\"status\":\"ok\",\"outputs\":[\"{}\"],\"ms\":{:.1}}}",
        file,
        t0.elapsed().as_secs_f64() * 1000.0
    );
    0
}

fn real_main() -> i32 {
    let t0 = Instant::now();
    let args: Vec<String> = std::env::args().collect();
    let prog = args.first().map(String::as_str).unwrap_or("traitimg-m05-rs");

    if args.len() < 2 {
        eprintln!("{}", usage(prog));
        return fail(2, "missing algorithm id");
    }
    match args[1].as_str() {
        "--list" => {
            print!("{}", MANIFEST_JSON);
            return 0;
        }
        "--help" | "-h" => {
            println!("{}", usage(prog));
            return 0;
        }
        "selftest" => return run_selftest(),
        _ => {}
    }

    let algo = match algos::find(&args[1]) {
        Some(a) => a,
        None => return fail(2, &format!("unknown algorithm '{}'", args[1])),
    };

    let (mut in_path, mut out_dir) = (None, None);
    let mut ps = Params::new();
    let mut i = 2;
    while i < args.len() {
        let a = args[i].as_str();
        if i + 1 >= args.len() {
            return fail(2, &format!("option '{}' needs a value", a));
        }
        let v = args[i + 1].as_str();
        match a {
            "--in" => in_path = Some(v),
            "--out" => out_dir = Some(v),
            "--param" => {
                if ps.add(v).is_err() {
                    return fail(2, &ps.err);
                }
            }
            _ => return fail(2, &format!("unknown option '{}'", a)),
        }
        i += 2;
    }
    let out_dir = match out_dir {
        Some(o) => o,
        None => return fail(2, "missing --out"),
    };
    let in_path = match in_path {
        Some(p) => p,
        None => return fail(2, &format!("missing --in (algorithm '{}' needs an input image)", algo.id)),
    };
    run(algo, &mut ps, in_path, out_dir, t0)
}

fn main() {
    std::process::exit(real_main());
}
