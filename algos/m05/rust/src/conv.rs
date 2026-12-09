//! Moteur de corrélation 2D — équivalent de conv.c (mêmes opérations dans le
//! même ordre, pour obtenir des résultats identiques à l'octet près).

use crate::plane::Plane;

pub const BORDER_ZERO: usize = 0; // pixels hors image = 0
pub const BORDER_REPLICATE: usize = 1; // on répète le pixel du bord (défaut)
pub const BORDER_MIRROR: usize = 2; // réflexion sans répéter le bord : f(-x) = f(x)
pub const BORDER_PARTIAL: usize = 3; // seule la portion du noyau dans l'image, renormalisée

pub const BORDER_NAMES: [&str; 4] = ["zero", "replicate", "mirror", "partial"];

pub fn kernel_sum(k: &[f64]) -> f64 {
    let mut s = 0.0;
    for v in k {
        s += v;
    }
    s
}

/// Ramène un indice dans [0, n) (replicate ou mirror comme imgio : -1 -> 1).
fn fold(mut i: i64, n: i64, border: usize) -> usize {
    if i >= 0 && i < n {
        return i as usize;
    }
    if border == BORDER_MIRROR && n > 1 {
        while i < 0 || i >= n {
            if i < 0 {
                i = -i;
            }
            if i >= n {
                i = 2 * (n - 1) - i;
            }
        }
        return i as usize;
    }
    if i < 0 { 0 } else { (n - 1) as usize }
}

/// Corrélation 2D (masque NON retourné) :
///   R(x,y) = Σ_v Σ_u I(x+u−cx, y+v−cy) · K(u,v),  cx=(kw−1)/2, cy=(kh−1)/2
/// `k` : kw×kh coefficients ligne par ligne. Noyau 1D : kh = 1 ou kw = 1.
/// Mode partial : seuls les termes dans l'image ; si la somme S du noyau est
/// non nulle, le résultat est multiplié par S / S_utilisée.
pub fn conv2d(input: &Plane, k: &[f64], kw: usize, kh: usize, border: usize) -> Plane {
    let (w, h) = (input.w as i64, input.h as i64);
    let (cx, cy) = (((kw - 1) / 2) as i64, ((kh - 1) / 2) as i64);
    let ksum = kernel_sum(k);
    let can_renorm = ksum.abs() > 1e-12;
    let d = &input.d;
    let mut out = Plane::new(input.w, input.h);

    for y in 0..h {
        for x in 0..w {
            let mut acc = 0.0;
            let inside = x - cx >= 0 && x + cx < w && y - cy >= 0 && y + cy < h;
            if inside {
                // chemin rapide : le noyau est entièrement dans l'image
                for v in 0..kh {
                    let row = ((y + v as i64 - cy) * w + (x - cx)) as usize;
                    let kr = &k[v * kw..(v + 1) * kw];
                    for u in 0..kw {
                        acc += d[row + u] * kr[u];
                    }
                }
            } else if border == BORDER_PARTIAL {
                let mut used = 0.0;
                for v in 0..kh {
                    let yy = y + v as i64 - cy;
                    if yy < 0 || yy >= h {
                        continue;
                    }
                    for u in 0..kw {
                        let xx = x + u as i64 - cx;
                        if xx < 0 || xx >= w {
                            continue;
                        }
                        acc += d[(yy * w + xx) as usize] * k[v * kw + u];
                        used += k[v * kw + u];
                    }
                }
                if can_renorm && used.abs() > 1e-12 {
                    acc *= ksum / used;
                }
            } else {
                for v in 0..kh {
                    let yy = y + v as i64 - cy;
                    for u in 0..kw {
                        let xx = x + u as i64 - cx;
                        let val = if xx >= 0 && xx < w && yy >= 0 && yy < h {
                            d[(yy * w + xx) as usize]
                        } else if border == BORDER_ZERO {
                            0.0
                        } else {
                            d[fold(yy, h, border) * input.w + fold(xx, w, border)]
                        };
                        acc += val * k[v * kw + u];
                    }
                }
            }
            out.d[(y * w + x) as usize] = acc;
        }
    }
    out
}
