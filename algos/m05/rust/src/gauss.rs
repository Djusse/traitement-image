//! Noyaux gaussiens — équivalent de gauss.c.

use crate::conv::{conv2d, BORDER_REPLICATE};
use crate::params::Params;
use crate::plane::Plane;

pub const GAUSS_KMAX: i64 = 31;

/// Lit et valide ksize (impair 3–31, défaut 5) et sigma (0.1–10, défaut 1.0).
pub fn params(ps: &mut Params) -> Result<(usize, f64), i32> {
    let ksize = ps.int("ksize", 5, 3, GAUSS_KMAX, true)? as usize;
    let sigma = ps.float("sigma", 1.0, 0.1, 10.0)?;
    Ok((ksize, sigma))
}

/// Noyau 2D : G(u,v) = exp(−(u²+v²)/(2σ²)), normalisé à 1.
pub fn kernel_2d(ksize: usize, sigma: f64) -> Vec<f64> {
    let c = ((ksize - 1) / 2) as i64;
    let mut k = vec![0.0; ksize * ksize];
    let mut sum = 0.0;
    for v in -c..=c {
        for u in -c..=c {
            let g = (-((u * u + v * v) as f64) / (2.0 * sigma * sigma)).exp();
            k[((v + c) as usize) * ksize + (u + c) as usize] = g;
            sum += g;
        }
    }
    k.iter_mut().for_each(|x| *x /= sum);
    k
}

/// Noyau 1D : g(u) = exp(−u²/(2σ²)), normalisé à 1 (G(u,v) = g(u)·g(v)).
pub fn kernel_1d(ksize: usize, sigma: f64) -> Vec<f64> {
    let c = ((ksize - 1) / 2) as i64;
    let mut k: Vec<f64> = (-c..=c).map(|u| (-((u * u) as f64) / (2.0 * sigma * sigma)).exp()).collect();
    let mut sum = 0.0;
    for v in &k {
        sum += v;
    }
    k.iter_mut().for_each(|x| *x /= sum);
    k
}

/// Filtre gaussien 2D (bord replicate).
pub fn filter_2d(input: &Plane, ksize: usize, sigma: f64) -> Plane {
    conv2d(input, &kernel_2d(ksize, sigma), ksize, ksize, BORDER_REPLICATE)
}
