//! Plan de calcul en f64 (calcul interne en double, conversion 8 bits
//! uniquement à l'écriture) — équivalent de plane.c.

use crate::imgio::Image;

#[derive(Clone, PartialEq, Debug)]
pub struct Plane {
    pub w: usize,
    pub h: usize,
    /// index = y * w + x, origine en haut à gauche
    pub d: Vec<f64>,
}

impl Plane {
    pub fn new(w: usize, h: usize) -> Plane {
        Plane { w, h, d: vec![0.0; w * h] }
    }

    /// Image 8 bits -> plan. Une image RVB est convertie en gris BT.601, sans arrondi.
    pub fn from_image(im: &Image) -> Plane {
        let mut p = Plane::new(im.w, im.h);
        for i in 0..im.w * im.h {
            p.d[i] = if im.c == 1 {
                im.px[i] as f64
            } else {
                let (r, g, b) = (im.px[i * 3] as f64, im.px[i * 3 + 1] as f64, im.px[i * 3 + 2] as f64);
                0.299 * r + 0.587 * g + 0.114 * b
            };
        }
        p
    }

    /// Un canal d'une image -> plan.
    pub fn from_channel(im: &Image, ch: usize) -> Plane {
        let mut p = Plane::new(im.w, im.h);
        for y in 0..im.h {
            for x in 0..im.w {
                p.d[y * im.w + x] = im.get(x, y, ch);
            }
        }
        p
    }

    /// Plan -> image grise 8 bits (clamp 0..255 + arrondi au plus proche).
    pub fn to_image(&self) -> Image {
        let mut im = Image::new(self.w, self.h, 1);
        for y in 0..self.h {
            for x in 0..self.w {
                im.set(x, y, 0, self.d[y * self.w + x]);
            }
        }
        im
    }
}
