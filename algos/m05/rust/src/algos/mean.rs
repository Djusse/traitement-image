//! mean — filtre moyenneur k×k (coefficients 1/k²), bord replicate.
//! Paramètre : ksize (impair 3–15, défaut 3). Équivalent de algo_mean.c.

use super::check;
use crate::conv::{conv2d, BORDER_REPLICATE};
use crate::params::{self, Params};
use crate::plane::Plane;

pub fn run(ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let ksize = ps.int("ksize", 3, 3, 15, true)? as usize;
    let input = match input {
        None => return Ok(None),
        Some(p) => p,
    };
    let k = vec![1.0 / (ksize * ksize) as f64; ksize * ksize];
    Ok(Some(conv2d(input, &k, ksize, ksize, BORDER_REPLICATE)))
}

// ------------------------------------------------------------------

pub fn selftest() -> i32 {
    let mut f = 0;
    let mut img = Plane::new(9, 9);
    img.d.iter_mut().for_each(|v| *v = 77.0);
    let r = run(&mut params::from(&["ksize=5"]), Some(&img));
    f += check(matches!(&r, Ok(Some(o)) if o.d.iter().all(|v| (v - 77.0).abs() < 1e-9)),
               "mean: image constante préservée (luminance conservée)");

    img.d.iter_mut().for_each(|v| *v = 10.0);
    img.d[4 * 9 + 4] = 250.0;
    let r = run(&mut params::from(&[]), Some(&img));
    f += check(matches!(&r, Ok(Some(o)) if (o.d[40] - 330.0 / 9.0).abs() < 1e-9
                        && (o.d[30] - 330.0 / 9.0).abs() < 1e-9 && (o.d[0] - 10.0).abs() < 1e-9),
               "mean: le pixel aberrant est étalé sur le voisinage 3x3");

    f += check(run(&mut params::from(&["ksize=4"]), None) == Err(2), "mean: rejette une taille paire");
    f += check(run(&mut params::from(&["ksize=17"]), None) == Err(2), "mean: rejette ksize > 15");
    f += check(run(&mut params::from(&["ksize=1"]), None) == Err(2), "mean: rejette ksize < 3");
    f
}
