//! Lot M01 — Socle : I/O, statistiques, conversions (version Rust).
//! Même contrat et mêmes sorties, à l'octet près, que la version C.

#[allow(dead_code)] // copie intégrale du code de référence, get_border compris
mod imgio;

use imgio::Image;
use std::path::Path;
use std::time::Instant;
use std::{env, fs, process};

/// Le manifeste de la version C, dont seuls le binaire et le langage changent.
const MANIFEST_JSON: &str = include_str!("../../manifest.json");

/// Codes retour du contrat (§3.7).
const RC_ARG: i32 = 2;
const RC_IMAGE: i32 = 3;
const RC_IMPOSSIBLE: i32 = 4;
const RC_INTERNAL: i32 = 5;

/// Code retour et message d'une erreur.
type Failure = (i32, String);

fn fail<T>(code: i32, message: String) -> Result<T, Failure> {
    Err((code, message))
}

// ------------------------------------------------------------- paramètres

/// L'indice 0..2 est celui du canal dans l'image ; GRAY = luminance BT.601.
const GRAY: usize = 3;
const CHANNELS: &[&str] = &["r", "g", "b", "gray"];
const RGB_CHANNELS: &[&str] = &["r", "g", "b"];

/// Unique paramètre d'un algorithme ; doit refléter manifest.json.
enum Param {
    None,
    /// Nom, valeurs possibles, indice de la valeur par défaut.
    Choice(&'static str, &'static [&'static str], usize),
    /// Nom, défaut, min, max.
    Int(&'static str, usize, usize, usize),
}

impl Param {
    fn name(&self) -> Option<&'static str> {
        match self {
            Param::None => None,
            Param::Choice(name, ..) | Param::Int(name, ..) => Some(name),
        }
    }

    fn default(&self) -> usize {
        match self {
            Param::None => 0,
            Param::Choice(_, _, default) | Param::Int(_, default, ..) => *default,
        }
    }

    fn parse(&self, text: &str) -> Result<usize, Failure> {
        match self {
            Param::None => Ok(0),
            Param::Choice(name, values, _) => match values.iter().position(|v| *v == text) {
                Some(index) => Ok(index),
                None => fail(RC_ARG, format!("paramètre {name}={text} : valeur non prévue")),
            },
            Param::Int(name, _, min, max) => {
                let digits = text.strip_prefix(['+', '-']).unwrap_or(text);
                if digits.is_empty() || !digits.bytes().all(|b| b.is_ascii_digit()) {
                    return fail(RC_ARG, format!("paramètre {name}={text} : entier attendu"));
                }
                // Un nombre trop grand pour i64 est, a fortiori, hors bornes.
                match text.parse::<i64>() {
                    Ok(v) if v >= *min as i64 && v <= *max as i64 => Ok(v as usize),
                    _ => fail(RC_ARG, format!("paramètre {name}={text} hors bornes [{min}, {max}]")),
                }
            }
        }
    }
}

// ---------------------------------------------------------------- calculs

/// Extrait un canal, ou la luminance (0.299 R + 0.587 G + 0.114 B) pour GRAY.
/// L'image grise est son propre canal gris.
fn extract_plane(im: &Image, channel: usize) -> Result<Image, Failure> {
    if im.c == 1 {
        if channel != GRAY {
            return fail(
                RC_IMPOSSIBLE,
                format!("canal {} demandé sur une image grise", CHANNELS[channel]),
            );
        }
        return Ok(im.clone());
    }
    let mut plane = Image::new(im.w, im.h, 1);
    for y in 0..im.h {
        for x in 0..im.w {
            let v = if channel == GRAY {
                0.299 * im.get(x, y, 0) + 0.587 * im.get(x, y, 1) + 0.114 * im.get(x, y, 2)
            } else {
                im.get(x, y, channel)
            };
            plane.set(x, y, 0, v);
        }
    }
    Ok(plane)
}

fn count_levels(plane: &Image) -> [usize; 256] {
    let mut hist = [0; 256];
    for &v in &plane.px {
        hist[v as usize] += 1;
    }
    hist
}

struct Stats {
    mean: f64,
    stddev: f64,
    median: f64,
    min: usize,
    max: usize,
}

/// Toutes les statistiques se déduisent de l'histogramme, en O(n).
fn compute_stats(hist: &[usize; 256]) -> Stats {
    let n: usize = hist.iter().sum();
    let mean = hist.iter().enumerate().map(|(v, &k)| k as f64 * v as f64).sum::<f64>() / n as f64;
    let squares: f64 = hist
        .iter()
        .enumerate()
        .map(|(v, &k)| k as f64 * (v as f64 - mean) * (v as f64 - mean))
        .sum();
    // Valeur de rang `rank` dans la liste triée des pixels.
    let ranked = |rank: usize| {
        let mut seen = 0;
        hist.iter()
            .position(|&k| {
                seen += k;
                seen > rank
            })
            .unwrap_or(0)
    };
    Stats {
        mean,
        stddev: (squares / n as f64).sqrt(),
        median: (ranked((n - 1) / 2) + ranked(n / 2)) as f64 / 2.0,
        min: ranked(0),
        max: ranked(n - 1),
    }
}

/// q = round(v/255·(L−1)), puis réétalement sur 0..255, avec L = 2^bits.
fn quantize_level(v: f64, bits: usize) -> f64 {
    let top = ((1u32 << bits) - 1) as f64;
    (v / 255.0 * top + 0.5).floor() * 255.0 / top
}

// ---------------------------------------------------------------- sorties

fn write_image(im: &Image, dir: &Path) -> Result<(), Failure> {
    im.write(&dir.join("result.pgm").to_string_lossy()).map_err(|e| (RC_INTERNAL, e))
}

fn write_json(dir: &Path, name: &str, json: String) -> Result<(), Failure> {
    let path = dir.join(name);
    fs::write(&path, json)
        .map_err(|e| (RC_INTERNAL, format!("écriture impossible : {} ({e})", path.display())))
}

fn json_counts(key: &str, counts: &[usize; 256]) -> String {
    let rows: Vec<String> = counts
        .chunks(16)
        .map(|row| row.iter().map(usize::to_string).collect::<Vec<_>>().join(","))
        .collect();
    format!("  \"{key}\": [\n    {}\n  ]", rows.join(",\n    "))
}

// ------------------------------------------------------------- algorithmes

fn run_info(im: &Image, _: usize, dir: &Path) -> Result<(), Failure> {
    let json = format!(
        "{{\n  \"width\": {},\n  \"height\": {},\n  \"channels\": {},\n  \"type\": \"{}\",\n  \
         \"min\": {},\n  \"max\": {},\n  \"size_bytes\": {}\n}}\n",
        im.w,
        im.h,
        im.c,
        if im.c == 1 { "grayscale" } else { "rgb" },
        im.px.iter().min().unwrap_or(&0),
        im.px.iter().max().unwrap_or(&0),
        im.px.len()
    );
    write_json(dir, "info.json", json)
}

fn run_histogram(im: &Image, channel: usize, dir: &Path) -> Result<(), Failure> {
    let hist = count_levels(&extract_plane(im, channel)?);
    let mut cumulative = hist;
    for i in 1..256 {
        cumulative[i] += cumulative[i - 1];
    }
    let json = format!(
        "{{\n{},\n{}\n}}\n",
        json_counts("histogram", &hist),
        json_counts("cumulative", &cumulative)
    );
    write_json(dir, "histogram.json", json)
}

fn run_stats(im: &Image, channel: usize, dir: &Path) -> Result<(), Failure> {
    let s = compute_stats(&count_levels(&extract_plane(im, channel)?));
    let json = format!(
        "{{\n  \"mean\": {:.2},\n  \"min\": {},\n  \"max\": {},\n  \"stddev\": {:.2},\n  \
         \"median\": {:.2},\n  \"range\": {}\n}}\n",
        s.mean,
        s.min,
        s.max,
        s.stddev,
        s.median,
        s.max - s.min
    );
    write_json(dir, "stats.json", json)
}

/// Partagé par channel_extract (canal choisi) et gray_from_rgb (luminance).
fn run_plane(im: &Image, channel: usize, dir: &Path) -> Result<(), Failure> {
    write_image(&extract_plane(im, channel)?, dir)
}

fn run_gray_from_rgb(im: &Image, _: usize, dir: &Path) -> Result<(), Failure> {
    run_plane(im, GRAY, dir)
}

fn run_quantize(im: &Image, bits: usize, dir: &Path) -> Result<(), Failure> {
    let mut plane = extract_plane(im, GRAY)?;
    for y in 0..plane.h {
        for x in 0..plane.w {
            let v = quantize_level(plane.get(x, y, 0), bits);
            plane.set(x, y, 0, v);
        }
    }
    write_image(&plane, dir)
}

fn run_downsample(im: &Image, factor: usize, dir: &Path) -> Result<(), Failure> {
    let plane = extract_plane(im, GRAY)?;
    let mut res = Image::new(im.w.div_ceil(factor), im.h.div_ceil(factor), 1);
    for y in 0..res.h {
        for x in 0..res.w {
            res.set(x, y, 0, plane.get(x * factor, y * factor, 0));
        }
    }
    write_image(&res, dir)
}

struct Algo {
    id: &'static str,
    output: &'static str,
    param: Param,
    run: fn(&Image, usize, &Path) -> Result<(), Failure>,
}

const ALGOS: &[Algo] = &[
    Algo { id: "info", output: "info.json", param: Param::None, run: run_info },
    Algo {
        id: "histogram",
        output: "histogram.json",
        param: Param::Choice("channel", CHANNELS, GRAY),
        run: run_histogram,
    },
    Algo {
        id: "stats",
        output: "stats.json",
        param: Param::Choice("channel", CHANNELS, GRAY),
        run: run_stats,
    },
    Algo { id: "gray_from_rgb", output: "result.pgm", param: Param::None, run: run_gray_from_rgb },
    Algo {
        id: "channel_extract",
        output: "result.pgm",
        param: Param::Choice("channel", RGB_CHANNELS, 0),
        run: run_plane,
    },
    Algo {
        id: "quantize",
        output: "result.pgm",
        param: Param::Int("bits", 4, 1, 8),
        run: run_quantize,
    },
    Algo {
        id: "downsample",
        output: "result.pgm",
        param: Param::Int("factor", 2, 1, 16),
        run: run_downsample,
    },
];

// --------------------------------------------------------------- selftest

fn roundtrip(dir: &Path, channels: usize, first: usize) -> bool {
    let mut a = Image::new(7, 5, channels);
    for (i, px) in a.px.iter_mut().enumerate() {
        *px = (i * 37 + first) as u8;
    }
    let path = dir.join("roundtrip.pnm");
    let path = path.to_string_lossy();
    a.write(&path).is_ok()
        && Image::read(&path).is_ok_and(|b| (b.w, b.h, b.c) == (7, 5, channels) && b.px == a.px)
}

fn run_selftest() -> i32 {
    let mut failures = 0;
    let mut check = |what: String, ok: bool| {
        eprintln!("{} {what}", if ok { "ok  " } else { "FAIL" });
        failures += i32::from(!ok);
    };

    let dir = env::temp_dir().join(format!("traitimg-m01-rs-{}", process::id()));
    check("dossier temporaire".into(), fs::create_dir(&dir).is_ok());
    // 9, 10, 13, 32 et 35 ressemblent à un blanc ou à un commentaire.
    for first in [1, 9, 10, 13, 32, 35] {
        for channels in [1, 3] {
            check(
                format!("aller-retour, {channels} canal(aux), premier pixel {first}"),
                roundtrip(&dir, channels, first),
            );
        }
    }
    fs::remove_dir_all(&dir).ok();

    let mut rgb = Image::new(1, 1, 3);
    rgb.px.copy_from_slice(&[255, 100, 10]);
    let pixel = |channel| extract_plane(&rgb, channel).map(|p| p.px[0]);
    check("luminance BT.601 de (255, 100, 10)".into(), pixel(GRAY) == Ok(136));
    check("canal vert".into(), pixel(1) == Ok(100));

    let mut hist = [0; 256];
    (hist[10], hist[20], hist[70]) = (1, 2, 1); // 10, 20, 20, 70
    let s = compute_stats(&hist);
    check("moyenne".into(), s.mean == 30.0);
    check("écart-type".into(), (s.stddev - 550f64.sqrt()).abs() < 1e-9);
    check("médiane, effectif pair".into(), s.median == 20.0);
    hist[20] = 0; // 10, 70
    check("médiane entre deux valeurs".into(), compute_stats(&hist).median == 40.0);

    for (v, bits, expected) in [(127.0, 1, 0.0), (128.0, 1, 255.0), (100.0, 2, 85.0), (201.0, 8, 201.0)] {
        check(
            format!("quantification {bits} bit(s), {v}"),
            (quantize_level(v, bits) - expected).abs() < 1e-9,
        );
    }
    eprintln!("selftest : {} ({failures} échec(s))", if failures == 0 { "OK" } else { "ÉCHEC" });
    i32::from(failures != 0)
}

// --------------------------------------------------------- ligne de commande

fn json_string(s: &str) -> String {
    let mut out = String::from("\"");
    for ch in s.chars() {
        match ch {
            '"' | '\\' => out.extend(['\\', ch]),
            c if (c as u32) < 0x20 => out.push_str(&format!("\\u{:04x}", c as u32)),
            c => out.push(c),
        }
    }
    out + "\""
}

fn usage(prog: &str) -> String {
    let ids: Vec<&str> = ALGOS.iter().map(|a| a.id).collect();
    format!(
        "Lot M01 - Socle : I/O, statistiques, conversions (Rust)\n\
         usage : {prog} <algo> --in <fichier.pgm|.ppm> --out <dossier> [--param nom=valeur]\n        \
         {prog} --list | --help | selftest\nalgorithmes : {}",
        ids.join(" ")
    )
}

/// Exécute l'algorithme demandé et retourne le nom du fichier produit.
fn run_command(args: &[String]) -> Result<&'static str, Failure> {
    let Some(algo) = ALGOS.iter().find(|a| a.id == args[0]) else {
        return fail(RC_ARG, format!("algorithme inconnu : {}", args[0]));
    };
    let (mut in_path, mut out_dir, mut value) = (None, None, None);
    let mut rest = args[1..].iter();
    while let Some(arg) = rest.next() {
        match (arg.as_str(), rest.next()) {
            ("--in", Some(path)) => in_path = Some(path),
            ("--out", Some(dir)) => out_dir = Some(dir),
            ("--param", Some(kv)) => {
                let Some((name, text)) = kv.split_once('=') else {
                    return fail(RC_ARG, format!("--param {kv} : forme nom=valeur attendue"));
                };
                if algo.param.name() != Some(name) {
                    return fail(RC_ARG, format!("paramètre inconnu pour {} : {name}", algo.id));
                }
                if value.is_some() {
                    return fail(RC_ARG, format!("paramètre {name} fourni deux fois"));
                }
                value = Some(algo.param.parse(text)?);
            }
            _ => return fail(RC_ARG, format!("argument inconnu ou incomplet : {arg}")),
        }
    }
    let Some(in_path) = in_path else {
        return fail(RC_ARG, "--in manquant".into());
    };
    let Some(out_dir) = out_dir.filter(|dir| !dir.is_empty()) else {
        return fail(RC_ARG, "--out manquant".into());
    };

    let im = Image::read(in_path)
        .map_err(|e| (RC_IMAGE, format!("image d'entrée illisible : {in_path} ({e})")))?;
    fs::create_dir_all(out_dir)
        .map_err(|e| (RC_INTERNAL, format!("dossier de sortie impossible : {out_dir} ({e})")))?;
    (algo.run)(&im, value.unwrap_or(algo.param.default()), Path::new(out_dir))?;
    Ok(algo.output)
}

fn main() {
    // args_os : un argument non UTF-8 ne doit pas interrompre le programme.
    let args: Vec<String> =
        env::args_os().map(|arg| arg.to_string_lossy().into_owned()).collect();
    let prog = args.first().map_or("traitimg-m01-rs", String::as_str);

    let start = Instant::now();
    let result = match args.get(1).map(String::as_str) {
        None => {
            eprintln!("{}", usage(prog));
            fail(RC_ARG, "algorithme manquant".into())
        }
        Some("--list") => {
            let manifest = MANIFEST_JSON
                .replace("\"binary\": \"traitimg-m01\"", "\"binary\": \"traitimg-m01-rs\"")
                .replace("\"language\": \"c\"", "\"language\": \"rust\"");
            print!("{manifest}");
            return;
        }
        Some("--help") => {
            println!("{}", usage(prog));
            return;
        }
        Some("selftest") => process::exit(run_selftest()),
        Some(_) => run_command(&args[1..]),
    };

    match result {
        Ok(output) => {
            let ms = start.elapsed().as_secs_f64() * 1e3;
            println!("{{\"status\":\"ok\",\"outputs\":[\"{output}\"],\"ms\":{ms:.2}}}");
        }
        Err((code, message)) => {
            eprintln!("erreur : {message}");
            println!(
                "{{\"status\":\"error\",\"code\":{code},\"message\":{}}}",
                json_string(&message)
            );
            process::exit(code);
        }
    }
}
