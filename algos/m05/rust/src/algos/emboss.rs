//! emboss (bonus) — relief : noyau [[-2,-1,0],[-1,1,1],[0,1,2]] non normalisé,
//! puis +128 pour rendre visibles les valeurs négatives. Bord replicate.

use super::check;
use crate::conv::{conv2d, BORDER_REPLICATE};
use crate::params::{self, Params};
use crate::plane::Plane;

const EMBOSS_K: [f64; 9] = [-2., -1., 0., -1., 1., 1., 0., 1., 2.];

pub fn run(_ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let input = match input {
        None => return Ok(None),
        Some(p) => p,
    };
    let mut out = conv2d(input, &EMBOSS_K, 3, 3, BORDER_REPLICATE);
    out.d.iter_mut().for_each(|v| *v += 128.0);
    Ok(Some(out))
}

// ------------------------------------------------------------------

pub fn selftest() -> i32 {
    let mut f = 0;
    let mut img = Plane::new(5, 5);
    img.d.iter_mut().for_each(|v| *v = 40.0);
    f += check(matches!(run(&mut params::from(&[]), Some(&img)), Ok(Some(o)) if (o.d[12] - 168.0).abs() < 1e-12),
               "emboss: zone plate -> valeur + 128");
    // rampe I = x : centre = ΣK + ΣK·u = 1 + 7, + 128
    for i in 0..25 {
        img.d[i] = (i % 5) as f64;
    }
    f += check(matches!(run(&mut params::from(&[]), Some(&img)), Ok(Some(o)) if (o.d[12] - 136.0).abs() < 1e-12),
               "emboss: rampe croissante -> relief clair (136)");
    f
}
