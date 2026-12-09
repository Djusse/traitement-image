//! gaussian_separable — même gaussienne en deux passes 1D : horizontale (1×k)
//! puis verticale (k×1). Coût O(2k) au lieu de O(k²) par pixel.
//! Paramètres : ksize (impair 3–31, 5), sigma (0.1–10, 1.0). Bord replicate.

use super::check;
use crate::conv::{conv2d, BORDER_REPLICATE};
use crate::gauss;
use crate::params::{self, Params};
use crate::plane::Plane;

pub fn run(ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let (ksize, sigma) = gauss::params(ps)?;
    let input = match input {
        None => return Ok(None),
        Some(p) => p,
    };
    let k = gauss::kernel_1d(ksize, sigma);
    let tmp = conv2d(input, &k, ksize, 1, BORDER_REPLICATE); // passe horizontale
    Ok(Some(conv2d(&tmp, &k, 1, ksize, BORDER_REPLICATE))) // passe verticale
}

// ------------------------------------------------------------------

pub fn selftest() -> i32 {
    let mut f = 0;
    let (k1, k2) = (gauss::kernel_1d(9, 1.7), gauss::kernel_2d(9, 1.7));
    let err = (0..81).map(|i| (k1[i / 9] * k1[i % 9] - k2[i]).abs()).fold(0.0, f64::max);
    f += check(err < 1e-15, "gaussian_separable: g(u)·g(v) = G(u,v)");

    let mut img = Plane::new(23, 17);
    for i in 0..23 * 17 {
        img.d[i] = ((i * 97 + (i / 23) * 31) % 256) as f64;
    }
    let sep = run(&mut params::from(&["ksize=7", "sigma=1.5"]), Some(&img));
    let full = gauss::filter_2d(&img, 7, 1.5);
    f += check(matches!(&sep, Ok(Some(s)) if s.d.iter().zip(&full.d).all(|(a, b)| (a - b).abs() < 1e-9)),
               "gaussian_separable: identique à gaussian 2D (écart < 1e-9)");
    f += check(run(&mut params::from(&["ksize=33"]), None) == Err(2), "gaussian_separable: rejette ksize > 31");
    f
}
