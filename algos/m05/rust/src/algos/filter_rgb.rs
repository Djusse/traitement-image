//! filter_rgb (bonus) — filtrage couleur canal par canal : le filtre choisi est
//! appliqué séparément sur R, G et B, puis recombiné (sortie result.ppm).
//! Seuls les paramètres du filtre choisi lui sont transmis ; les défauts sont
//! ceux du manifeste de filter_rgb (pas ceux du filtre). Équivalent de
//! algo_filter_rgb.c.

use super::{check, convolve, emboss, gaussian, gaussian_separable, mean, sharpen, AlgoFn};
use crate::conv::{BORDER_NAMES, BORDER_REPLICATE};
use crate::imgio::Image;
use crate::params::{self, Param, Params};
use crate::plane::Plane;

const FILTERS: &[(&str, AlgoFn, &[&str])] = &[
    ("convolve", convolve::run, &["preset", "ksize", "kernel", "normalize", "border"]),
    ("mean", mean::run, &["ksize"]),
    ("gaussian", gaussian::run, &["ksize", "sigma"]),
    ("gaussian_separable", gaussian_separable::run, &["ksize", "sigma"]),
    ("sharpen", sharpen::run, &["amount", "ksize", "sigma"]),
    ("emboss", emboss::run, &[]),
];
const FILTER_NAMES: [&str; 6] = ["convolve", "mean", "gaussian", "gaussian_separable", "sharpen", "emboss"];

/// Défauts de filter_rgb (identiques au manifeste).
const DEFAULTS: &[(&str, &str)] = &[
    ("ksize", "3"), ("sigma", "1.0"), ("amount", "1.0"), ("normalize", "false"),
    ("border", "replicate"), ("preset", "custom"), ("kernel", "0,0,0,0,1,0,0,0,0"),
];

/// Paramètres du sous-filtre : valeur de l'utilisateur, sinon défaut de filter_rgb.
fn sub_params(ps: &Params, names: &[&str]) -> Params {
    let mut sub = Params::new();
    for name in names {
        let value = ps.items.iter().find(|p| p.name == *name).map(|p| p.value.clone())
            .or_else(|| DEFAULTS.iter().find(|d| d.0 == *name).map(|d| d.1.to_string()))
            .unwrap_or_default();
        sub.items.push(Param { name: name.to_string(), value, used: false });
    }
    sub
}

pub fn run(ps: &mut Params, input: Option<&Image>) -> Result<Option<Image>, i32> {
    // validation de tous les paramètres déclarés (bornes les plus larges)
    let filter = ps.enumeration("filter", &FILTER_NAMES, 2)?;
    ps.int("ksize", 3, 3, 31, true)?;
    ps.float("sigma", 1.0, 0.1, 10.0)?;
    ps.float("amount", 1.0, 0.0, 5.0)?;
    ps.boolean("normalize", false)?;
    ps.enumeration("border", &BORDER_NAMES, BORDER_REPLICATE)?;
    ps.string("preset", "custom");
    ps.string("kernel", "");
    // un paramètre inconnu est rejeté ensuite par main (check_unused)

    // validation spécifique au filtre choisi (ex. ksize ≤ 15 pour mean)
    let (name, f, names) = FILTERS[filter];
    let mut sub = sub_params(ps, names);
    if f(&mut sub, None).is_err() {
        let err: String = sub.err.chars().take(400).collect();
        return ps.fail(format!("filter {}: {}", name, err));
    }
    let input = match input {
        None => return Ok(None),
        Some(im) => im,
    };

    // filtrage indépendant de chaque canal
    let mut out = Image::new(input.w, input.h, 3);
    for ch in 0..3 {
        let mut sub = sub_params(ps, names);
        let r = match f(&mut sub, Some(&Plane::from_channel(input, ch))) {
            Ok(Some(r)) => r,
            Ok(None) => return Err(5),
            Err(code) => {
                ps.err = sub.err;
                return Err(code);
            }
        };
        for y in 0..input.h {
            for x in 0..input.w {
                out.set(x, y, ch, r.d[y * input.w + x]);
            }
        }
    }
    Ok(Some(out))
}

// ------------------------------------------------------------------

fn run_with(input: Option<&Image>, args: &[&str]) -> Result<Option<Image>, i32> {
    run(&mut params::from(args), input)
}

pub fn selftest() -> i32 {
    let mut f = 0;
    let (w, h) = (9usize, 7usize);
    let mut im = Image::new(w, h, 3);
    for y in 0..h {
        for x in 0..w {
            let i = (y * w + x) * 3;
            im.px[i] = (x * 25) as u8; // R : rampe
            im.px[i + 1] = (y * 30) as u8; // G : rampe
            im.px[i + 2] = if x == 4 { 255 } else { 0 }; // B : ligne
        }
    }

    // chaque canal = filtre appliqué au canal seul
    let o = run_with(Some(&im), &["filter=mean"]);
    let ok = match &o {
        Ok(Some(o)) => (0..3).all(|ch| {
            let r = mean::run(&mut Params::new(), Some(&Plane::from_channel(&im, ch))).unwrap().unwrap();
            let g = r.to_image();
            (0..w * h).all(|i| o.px[i * 3 + ch] == g.px[i])
        }),
        _ => false,
    };
    f += check(ok, "filter_rgb: chaque canal filtré indépendamment (mean)");
    f += check(matches!(&o, Ok(Some(o)) if o.px[(3 * w + 3) * 3 + 2] == 85 && o.px[(3 * w + 1) * 3 + 2] == 0),
               "filter_rgb: les canaux ne se mélangent pas");

    let a = run_with(Some(&im), &[]);
    let b = run_with(Some(&im), &["filter=gaussian", "ksize=3"]);
    f += check(matches!((&a, &b), (Ok(Some(a)), Ok(Some(b))) if a.px == b.px),
               "filter_rgb: défauts du manifeste transmis au filtre (ksize = 3)");

    f += check(run_with(None, &["filter=median"]).is_err(), "filter_rgb: rejette un filtre inconnu");
    f += check(run_with(None, &["filter=mean", "ksize=21"]).is_err(), "filter_rgb: applique les bornes du filtre choisi (mean : ksize ≤ 15)");
    f += check(run_with(None, &["filter=gaussian", "sigma=50"]).is_err(), "filter_rgb: rejette sigma hors bornes");
    f
}
