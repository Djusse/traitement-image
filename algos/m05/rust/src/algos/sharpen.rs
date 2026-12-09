//! sharpen — accentuation par masque flou : out = in + amount·(in − gauss(in)).
//! Paramètres : amount (0–5, 1.0), ksize (impair 3–31, 5), sigma (0.1–10, 1.0).

use super::check;
use crate::gauss;
use crate::params::{self, Params};
use crate::plane::Plane;

pub fn run(ps: &mut Params, input: Option<&Plane>) -> Result<Option<Plane>, i32> {
    let amount = ps.float("amount", 1.0, 0.0, 5.0)?;
    let (ksize, sigma) = gauss::params(ps)?;
    let input = match input {
        None => return Ok(None),
        Some(p) => p,
    };
    let mut out = gauss::filter_2d(input, ksize, sigma);
    for (o, i) in out.d.iter_mut().zip(&input.d) {
        *o = i + amount * (i - *o);
    }
    Ok(Some(out))
}

// ------------------------------------------------------------------

pub fn selftest() -> i32 {
    let mut f = 0;
    let mut img = Plane::new(12, 5);
    for y in 0..5 {
        for x in 0..12 {
            img.d[y * 12 + x] = if x < 6 { 50.0 } else { 200.0 };
        }
    }
    f += check(matches!(run(&mut params::from(&["amount=0"]), Some(&img)), Ok(Some(o)) if o.d == img.d),
               "sharpen: amount = 0 -> image inchangée");

    let r = run(&mut params::from(&[]), Some(&img));
    let g = gauss::filter_2d(&img, 5, 1.0);
    let want = img.d[30] + (img.d[30] - g.d[30]);
    f += check(matches!(&r, Ok(Some(o)) if (o.d[30] - want).abs() < 1e-12), "sharpen: out = in + amount·(in − gauss(in))");
    f += check(matches!(&r, Ok(Some(o)) if o.d[30] > 200.0 && o.d[29] < 50.0), "sharpen: contour accentué (dépassement des deux côtés)");
    f += check(matches!(&r, Ok(Some(o)) if (o.d[24] - 50.0).abs() < 1e-9 && (o.d[35] - 200.0).abs() < 1e-9),
               "sharpen: zones uniformes inchangées");

    f += check(run(&mut params::from(&["amount=5.5"]), None) == Err(2), "sharpen: rejette amount > 5");
    f += check(run(&mut params::from(&["amount=-1"]), None) == Err(2), "sharpen: rejette amount < 0");
    f
}
