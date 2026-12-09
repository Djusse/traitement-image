//! convolve — convolution générique avec un noyau fourni par l'utilisateur
//! ou prédéfini (équivalent de algo_convolve.c).
//! Paramètres : preset (custom), ksize (impair 3–15, 3), kernel (ksize²
//! flottants CSV), normalize (false), border (replicate).
//! Si preset != custom, ksize et kernel sont ignorés.

use super::check;
use crate::conv::{conv2d, kernel_sum, BORDER_NAMES, BORDER_REPLICATE};
use crate::params::{self, Params};
use crate::plane::Plane;

const KMAX: i64 = 15;

/// (nom, taille, diviseur, coefficients) — noyaux des chapitres 3 et 5.
const PRESETS: &[(&str, usize, f64, &[f64])] = &[
    ("identity", 3, 1.0, &[0., 0., 0., 0., 1., 0., 0., 0., 0.]),
    ("box3", 3, 9.0, &[1., 1., 1., 1., 1., 1., 1., 1., 1.]),
    ("gauss3", 3, 16.0, &[1., 2., 1., 2., 4., 2., 1., 2., 1.]),
    ("gauss5", 5, 98.0, &[1., 2., 3., 2., 1.,
                          2., 6., 8., 6., 2.,
                          3., 8., 10., 8., 3.,
                          2., 6., 8., 6., 2.,
                          1., 2., 3., 2., 1.]), // masque du cours
    ("sobel_x", 3, 1.0, &[-1., 0., 1., -2., 0., 2., -1., 0., 1.]),
    ("sobel_y", 3, 1.0, &[-1., -2., -1., 0., 0., 0., 1., 2., 1.]),
    ("prewitt_x", 3, 1.0, &[-1., 0., 1., -1., 0., 1., -1., 0., 1.]),
    ("prewitt_y", 3, 1.0, &[-1., -1., -1., 0., 0., 0., 1., 1., 1.]),
    ("laplacian4", 3, 1.0, &[0., 1., 0., 1., -4., 1., 0., 1., 0.]),
    ("laplacian8", 3, 1.0, &[1., 1., 1., 1., -8., 1., 1., 1., 1.]),
    ("sharpen3", 3, 1.0, &[0., -1., 0., -1., 5., -1., 0., -1., 0.]),
];

const PRESET_NAMES: [&str; 12] = [
    "custom", "identity", "box3", "gauss3", "gauss5", "sobel_x", "sobel_y",
    "prewitt_x", "prewitt_y", "laplacian4", "laplacian8", "sharpen3",
];

/// Lit "a,b,c,..." : exactement n flottants finis.
fn parse_kernel(ps: &mut Params, s: &str, n: usize) -> Result<Vec<f64>, i32> {
    let mut k = Vec::with_capacity(n);
    for (i, tok) in s.split(',').enumerate() {
        match tok.trim().parse::<f64>() {
            Ok(v) if v.is_finite() => k.push(v),
            _ => return ps.fail(format!("parameter 'kernel': value #{} is not a number", i + 1)),
        }
    }
    if k.len() != n {
        return ps.fail(format!("parameter 'kernel': {} values given, ksize*ksize = {} expected", k.len(), n));
    }
    Ok(k)
}

pub fn run(ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let preset = ps.enumeration("preset", &PRESET_NAMES, 0)?;
    let mut ksize = ps.int("ksize", 3, 3, KMAX, true)? as usize;
    let kstr = ps.string("kernel", "0,0,0,0,1,0,0,0,0");
    let normalize = ps.boolean("normalize", false)?;
    let border = ps.enumeration("border", &BORDER_NAMES, BORDER_REPLICATE)?;
    let mut k = if preset == 0 {
        parse_kernel(ps, &kstr, ksize * ksize)?
    } else {
        let (_, size, div, coefs) = PRESETS[preset - 1];
        ksize = size;
        coefs.iter().map(|c| c / div).collect()
    };
    let input = match input {
        None => return Ok(None),
        Some(p) => p,
    };

    // normalisation AVANT application ; ignorée si la somme est nulle (§4)
    let s = kernel_sum(&k);
    if normalize && s.abs() > 1e-12 {
        for v in k.iter_mut() {
            *v /= s;
        }
    }
    Ok(Some(conv2d(input, &k, ksize, ksize, border)))
}

// ------------------------------------------------------------------

fn ramp3x3() -> Plane {
    let mut p = Plane::new(3, 3);
    for i in 0..9 {
        p.d[i] = (i + 1) as f64;
    }
    p
}

fn conv(input: Option<&Plane>, args: &[&str]) -> Result<Option<Plane>, i32> {
    run(&mut params::from(args), input)
}

fn at(r: &Result<Option<Plane>, i32>, i: usize) -> f64 {
    match r {
        Ok(Some(p)) => p.d[i],
        _ => f64::NAN,
    }
}

pub fn selftest() -> i32 {
    let mut f = 0;
    let img = ramp3x3();
    let inp = Some(&img);

    f += check(matches!(conv(inp, &[]), Ok(Some(p)) if p.d == img.d), "convolve: noyau identité par défaut -> image inchangée");
    let r = conv(inp, &["kernel=0,0,0,0,0,1,0,0,0", "border=zero"]);
    f += check(at(&r, 4) == 6.0 && at(&r, 2) == 0.0, "convolve: corrélation, masque non retourné (centre=6, bord zero=0)");
    f += check(at(&conv(inp, &["kernel=1,1,1,1,1,1,1,1,1"]), 0) == 21.0, "convolve: bord replicate (coin = 21)");
    f += check(at(&conv(inp, &["kernel=1,1,1,1,1,1,1,1,1", "border=zero"]), 0) == 12.0, "convolve: bord zero (coin = 12)");
    f += check(at(&conv(inp, &["kernel=1,1,1,1,1,1,1,1,1", "border=mirror"]), 0) == 33.0, "convolve: bord mirror (coin = 33)");
    let r = conv(inp, &["kernel=1,1,1,1,1,1,1,1,1", "border=partial", "normalize=true"]);
    f += check((at(&r, 0) - 3.0).abs() < 1e-12 && (at(&r, 4) - 5.0).abs() < 1e-12, "convolve: bord partial + normalize (coin = 3, centre = 5)");
    f += check(at(&conv(inp, &["kernel=-1,0,1,-2,0,2,-1,0,1", "normalize=true"]), 4) == 8.0, "convolve: somme nulle -> normalize ignoré (Sobel centre = 8)");

    f += check(conv(None, &["kernel=1,1,1"]) == Err(2), "convolve: rejette ksize² != nombre de valeurs");
    f += check(conv(None, &["ksize=4"]) == Err(2), "convolve: rejette une taille paire");
    f += check(conv(None, &["kernel=0,0,0,0,1;5,0,0,0,0"]) == Err(2), "convolve: rejette un séparateur invalide");
    f += check(conv(None, &["border=wrap"]) == Err(2), "convolve: rejette un mode de bord inconnu");

    f += check(matches!(conv(inp, &["preset=identity", "kernel=1,2"]), Ok(Some(p)) if p.d == img.d), "convolve: preset identity (kernel ignoré)");
    f += check(at(&conv(inp, &["preset=sobel_x"]), 4) == 8.0, "convolve: preset sobel_x = noyau saisi à la main (centre = 8)");
    let g5: f64 = PRESETS[3].3.iter().sum();
    f += check((at(&conv(inp, &["preset=gauss5"]), 4) - 5.0).abs() < 1e-12 && g5 == 98.0, "convolve: preset gauss5 du cours (somme 98, normalisé)");
    f += check(conv(None, &["preset=roberts"]) == Err(2), "convolve: rejette un preset inconnu");
    f
}
