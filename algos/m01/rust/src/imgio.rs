use std::fs;

#[derive(Clone)]
pub struct Image {
    pub w: usize,
    pub h: usize,
    pub c: usize,
    pub px: Vec<u8>,
}

impl Image {
    pub fn new(w: usize, h: usize, c: usize) -> Image {
        Image { w, h, c, px: vec![0; w * h * c] }
    }

    #[inline]
    pub fn get(&self, x: usize, y: usize, ch: usize) -> f64 {
        self.px[(y * self.w + x) * self.c + ch] as f64
    }

    #[inline]
    pub fn set(&mut self, x: usize, y: usize, ch: usize, v: f64) {
        let iv = if v >= 0.0 { (v + 0.5) as i32 } else { (v - 0.5) as i32 };
        let clamped = iv.clamp(0, 255) as u8;
        self.px[(y * self.w + x) * self.c + ch] = clamped;
    }

    /// mode : 0 = zero, 1 = replicate, 2 = mirror
    pub fn get_border(&self, x: i64, y: i64, ch: usize, mode: i32) -> f64 {
        let w = self.w as i64;
        let h = self.h as i64;
        if x >= 0 && y >= 0 && x < w && y < h {
            return self.get(x as usize, y as usize, ch);
        }
        if mode == 0 {
            return 0.0;
        }
        let (mut x, mut y) = (x, y);
        if mode == 1 {
            x = x.clamp(0, w - 1);
            y = y.clamp(0, h - 1);
            return self.get(x as usize, y as usize, ch);
        }
        let mut iter = 0;
        while (x < 0 || y < 0 || x >= w || y >= h) && iter < 100 {
            if x < 0 { x = -x; }
            if x >= w { x = 2 * (w - 1) - x; }
            if y < 0 { y = -y; }
            if y >= h { y = 2 * (h - 1) - y; }
            iter += 1;
        }
        x = x.clamp(0, w - 1);
        y = y.clamp(0, h - 1);
        self.get(x as usize, y as usize, ch)
    }

    pub fn read(path: &str) -> Result<Image, String> {
        let data = fs::read(path).map_err(|e| format!("cannot read {}: {}", path, e))?;
        let mut i = 0usize;
        let magic = token(&data, &mut i)
            .ok_or_else(|| "missing magic".to_string())?
            .to_string();
        let c = match magic.as_str() {
            "P5" | "P2" => 1,
            "P6" | "P3" => 3,
            _ => return Err(format!("unsupported magic: {}", magic)),
        };
        let w: usize = token(&data, &mut i)
            .ok_or_else(|| "missing width".to_string())?
            .parse().map_err(|_| "invalid width".to_string())?;
        let h: usize = token(&data, &mut i)
            .ok_or_else(|| "missing height".to_string())?
            .parse().map_err(|_| "invalid height".to_string())?;
        let maxv: usize = token(&data, &mut i)
            .ok_or_else(|| "missing maxval".to_string())?
            .parse().map_err(|_| "invalid maxval".to_string())?;
        if w == 0 || h == 0 {
            return Err("empty image".to_string());
        }
        if maxv == 0 || maxv > 255 {
            return Err("only maxval <= 255 is supported".to_string());
        }

        let mut im = Image::new(w, h, c);
        if magic == "P5" || magic == "P6" {
            if i < data.len() { i += 1; } // un seul blanc
            let n = w * h * c;
            if i + n > data.len() {
                return Err("truncated image data".to_string());
            }
            im.px.copy_from_slice(&data[i..i + n]);
        } else {
            for k in 0..w * h * c {
                let v: i32 = token(&data, &mut i)
                    .ok_or_else(|| "missing pixel".to_string())?
                    .parse().map_err(|_| "invalid pixel".to_string())?;
                im.px[k] = v.clamp(0, 255) as u8;
            }
        }
        Ok(im)
    }

    pub fn write(&self, path: &str) -> Result<(), String> {
        let mut out = Vec::with_capacity(self.w * self.h * self.c + 32);
        let magic = if self.c == 1 { "P5" } else { "P6" };
        out.extend_from_slice(format!("{}\n{} {}\n255\n", magic, self.w, self.h).as_bytes());
        out.extend_from_slice(&self.px);
        fs::write(path, out).map_err(|e| format!("cannot write {}: {}", path, e))
    }
}

fn skip(data: &[u8], i: &mut usize) {
    loop {
        while *i < data.len() && (data[*i] as char).is_ascii_whitespace() {
            *i += 1;
        }
        if *i < data.len() && data[*i] == b'#' {
            while *i < data.len() && data[*i] != b'\n' {
                *i += 1;
            }
        } else {
            break;
        }
    }
}

fn token<'a>(data: &'a [u8], i: &mut usize) -> Option<&'a str> {
    skip(data, i);
    let start = *i;
    while *i < data.len() && !(data[*i] as char).is_ascii_whitespace() {
        *i += 1;
    }
    if *i == start {
        None
    } else {
        std::str::from_utf8(&data[start..*i]).ok()
    }
}
