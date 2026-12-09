//! gaussian — filtre gaussien 2D, noyau exp(−(u²+v²)/(2σ²)) normalisé à 1.
//! Paramètres : ksize (impair 3–31, 5), sigma (0.1–10, 1.0). Bord replicate.

use super::check;
use crate::gauss;
use crate::params::{self, Params};
use crate::plane::Plane;

pub fn run(ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let (ksize, sigma) = gauss::params(ps)?;
    Ok(input.map(|p| gauss::filter_2d(p, ksize, sigma)))
}

// ------------------------------------------------------------------

pub fn selftest() -> i32 {
    let mut f = 0;
    let k = gauss::kernel_2d(5, 1.0);
    let s: f64 = k.iter().sum();
    let sym = (0..25).all(|i| (k[i] - k[24 - i]).abs() < 1e-15 && (k[i] - k[(i % 5) * 5 + i / 5]).abs() < 1e-15);
    let peak = (0..25).all(|i| i == 12 || k[i] < k[12]);
    f += check((s - 1.0).abs() < 1e-12, "gaussian: noyau normalisé (somme = 1)");
    f += check(sym, "gaussian: noyau symétrique");
    f += check(peak, "gaussian: maximum au centre");
    f += check((k[12] / k[13] - 0.5f64.exp()).abs() < 1e-12, "gaussian: k(0,0)/k(1,0) = exp(1/2σ²)");

    let mut img = Plane::new(11, 11);
    img.d.iter_mut().for_each(|v| *v = 123.0);
    let r = run(&mut params::from(&["ksize=7", "sigma=2.5"]), Some(&img));
    f += check(matches!(&r, Ok(Some(o)) if o.d.iter().all(|v| (v - 123.0).abs() < 1e-9)), "gaussian: image constante préservée");

    f += check(run(&mut params::from(&["ksize=6"]), None) == Err(2), "gaussian: rejette une taille paire");
    f += check(run(&mut params::from(&["sigma=0"]), None) == Err(2), "gaussian: rejette sigma < 0.1");
    f += check(run(&mut params::from(&["sigma=1,5"]), None) == Err(2), "gaussian: rejette la virgule décimale");
    f
}
