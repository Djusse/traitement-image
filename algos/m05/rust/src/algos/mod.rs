//! Table des algorithmes du lot (un fichier par algorithme, comme en C).

pub mod convolve;
pub mod emboss;
pub mod filter_rgb;
pub mod gaussian;
pub mod gaussian_separable;
pub mod mean;
pub mod sharpen;

use crate::imgio::Image;
use crate::params::Params;
use crate::plane::Plane;

/// Algorithme « gris » : plan -> plan (sortie result.pgm).
/// `input == None` : validation des paramètres seule, retourne Ok(None).
/// Erreur : code retour (2 paramètre, 5 mémoire), message dans `ps.err`.
pub type AlgoFn = fn(&mut Params, Option<&Plane>) -> Result<Option<Plane>, i32>;

/// Algorithme « couleur » : image RVB -> image RVB (sortie result.ppm).
pub type RgbFn = fn(&mut Params, Option<&Image>) -> Result<Option<Image>, i32>;

/// Auto-test : retourne le nombre d'échecs.
pub type SelftestFn = fn() -> i32;

pub enum Kind {
    Gray(AlgoFn),
    Rgb(RgbFn),
}

pub struct Algo {
    pub id: &'static str,
    pub kind: Kind,
    pub selftest: SelftestFn,
}

pub const ALGOS: &[Algo] = &[
    Algo { id: "convolve", kind: Kind::Gray(convolve::run), selftest: convolve::selftest },
    Algo { id: "mean", kind: Kind::Gray(mean::run), selftest: mean::selftest },
    Algo { id: "gaussian", kind: Kind::Gray(gaussian::run), selftest: gaussian::selftest },
    Algo { id: "gaussian_separable", kind: Kind::Gray(gaussian_separable::run), selftest: gaussian_separable::selftest },
    Algo { id: "sharpen", kind: Kind::Gray(sharpen::run), selftest: sharpen::selftest },
    Algo { id: "emboss", kind: Kind::Gray(emboss::run), selftest: emboss::selftest },
    Algo { id: "filter_rgb", kind: Kind::Rgb(filter_rgb::run), selftest: filter_rgb::selftest },
];

pub fn find(id: &str) -> Option<&'static Algo> {
    ALGOS.iter().find(|a| a.id == id)
}

/// Affiche une ligne d'auto-test sur stderr ; retourne 0 si OK, 1 sinon.
pub fn check(cond: bool, what: &str) -> i32 {
    eprintln!("  [{}] {}", if cond { " OK " } else { "FAIL" }, what);
    if cond { 0 } else { 1 }
}
