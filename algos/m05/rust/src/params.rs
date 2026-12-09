//! Gestion des `--param nom=valeur` (contrat §3.4) — équivalent de params.c.
//! Toute valeur invalide ou hors bornes est rejetée (code 2) ; les paramètres
//! absents prennent la valeur par défaut du manifeste.

pub const PARAMS_MAX: usize = 32;

#[derive(Clone)]
pub struct Param {
    pub name: String,
    pub value: String,
    pub used: bool,
}

#[derive(Default, Clone)]
pub struct Params {
    pub items: Vec<Param>,
    /// message d'erreur du dernier échec
    pub err: String,
}

impl Params {
    pub fn new() -> Self {
        Params::default()
    }

    /// Ajoute "nom=valeur". Erreur (code 2) si syntaxe invalide, doublon, trop de paramètres.
    pub fn add(&mut self, arg: &str) -> Result<(), i32> {
        let eq = match arg.find('=') {
            Some(i) if i > 0 => i,
            _ => return self.fail(format!("invalid --param '{}' (expected name=value)", arg)),
        };
        if self.items.len() >= PARAMS_MAX {
            return self.fail(format!("too many --param (max {})", PARAMS_MAX));
        }
        let name = &arg[..eq];
        if self.items.iter().any(|p| p.name == name) {
            return self.fail(format!("parameter '{}' given twice", name));
        }
        self.items.push(Param { name: name.to_string(), value: arg[eq + 1..].to_string(), used: false });
        Ok(())
    }

    pub fn fail<T>(&mut self, msg: String) -> Result<T, i32> {
        self.err = msg;
        Err(2)
    }

    fn lookup(&mut self, name: &str) -> Option<String> {
        for p in self.items.iter_mut() {
            if p.name == name {
                p.used = true;
                return Some(p.value.clone());
            }
        }
        None
    }

    pub fn int(&mut self, name: &str, def: i64, min: i64, max: i64, odd: bool) -> Result<i64, i32> {
        let val = match self.lookup(name) {
            None => def,
            Some(v) => match v.trim_start().parse::<i64>() {
                Ok(n) => n,
                Err(_) => return self.fail(format!("parameter '{}': '{}' is not an integer", name, v)),
            },
        };
        if val < min || val > max {
            return self.fail(format!("parameter '{}' = {} out of range [{}, {}]", name, val, min, max));
        }
        if odd && val % 2 == 0 {
            return self.fail(format!("parameter '{}' = {} must be odd", name, val));
        }
        Ok(val)
    }

    pub fn float(&mut self, name: &str, def: f64, min: f64, max: f64) -> Result<f64, i32> {
        let val = match self.lookup(name) {
            None => def,
            Some(v) => match v.trim_start().parse::<f64>() {
                Ok(x) if x.is_finite() => x,
                _ => return self.fail(format!("parameter '{}': '{}' is not a number", name, v)),
            },
        };
        if val < min || val > max {
            return self.fail(format!("parameter '{}' = {} out of range [{}, {}]", name, val, min, max));
        }
        Ok(val)
    }

    pub fn boolean(&mut self, name: &str, def: bool) -> Result<bool, i32> {
        match self.lookup(name).as_deref() {
            None => Ok(def),
            Some("true") => Ok(true),
            Some("false") => Ok(false),
            Some(v) => {
                let msg = format!("parameter '{}': '{}' is not true/false", name, v);
                self.fail(msg)
            }
        }
    }

    /// Retourne l'indice de la valeur dans `values`.
    pub fn enumeration(&mut self, name: &str, values: &[&str], def_index: usize) -> Result<usize, i32> {
        match self.lookup(name) {
            None => Ok(def_index),
            Some(v) => match values.iter().position(|x| *x == v) {
                Some(i) => Ok(i),
                None => self.fail(format!("parameter '{}': invalid value '{}'", name, v)),
            },
        }
    }

    pub fn string(&mut self, name: &str, def: &str) -> String {
        self.lookup(name).unwrap_or_else(|| def.to_string())
    }

    /// Rejette (code 2) tout paramètre fourni mais non lu par l'algorithme.
    pub fn check_unused(&mut self) -> Result<(), i32> {
        if let Some(p) = self.items.iter().find(|p| !p.used) {
            let msg = format!("unknown parameter '{}'", p.name);
            return self.fail(msg);
        }
        Ok(())
    }
}

/// Construit des paramètres à partir de "nom=valeur" (utilisé par les auto-tests).
pub fn from(args: &[&str]) -> Params {
    let mut ps = Params::new();
    for a in args {
        let _ = ps.add(a);
    }
    ps
}
