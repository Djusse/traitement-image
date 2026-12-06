mod imgio;

use imgio::Image;
use std::collections::HashMap;
use std::env;
use std::fs;
use std::path::Path;

const MANIFEST_JSON: &str = r#"{
"schema":1,
"group":"M01",
"owner":"Delta",
"binary":"traitimg-m01-rs",
"language":"rust",
"algorithms":[
{"id":"info","label":"Informations sur l'image","chapter":1,"summary":"Renvoie les métadonnées de l'image : dimensions, canaux, min/max, taille mémoire.","status":"obligatoire","input":"any","outputs":[{"file":"info.json","type":"json","label":"Métadonnées"}],"params":[]},
{"id":"histogram","label":"Histogramme","chapter":2,"summary":"Calcule l'histogramme 256 bins et l'histogramme cumulé du canal demandé.","status":"obligatoire","input":"any","outputs":[{"file":"histogram.json","type":"json","label":"Histogramme"}],"params":[{"name":"channel","label":"Canal","type":"enum","values":["gray","r","g","b"],"default":"gray"}]},
{"id":"stats","label":"Statistiques globales","chapter":2,"summary":"Statistiques globales : moyenne, min, max, écart-type, médiane, dynamique.","status":"obligatoire","input":"any","outputs":[{"file":"stats.json","type":"json","label":"Statistiques"}],"params":[{"name":"channel","label":"Canal","type":"enum","values":["gray","r","g","b"],"default":"gray"}]},
{"id":"gray_from_rgb","label":"Conversion RGB → Gris","chapter":2,"summary":"Convertit une image couleur en niveaux de gris (BT.601), ou identité si déjà grise.","status":"obligatoire","input":"any","outputs":[{"file":"result.pgm","type":"gray","label":"Image en niveaux de gris"}],"params":[]},
{"id":"channel_extract","label":"Extraction de canal","chapter":2,"summary":"Extrait un canal R, G ou B d'une image couleur.","status":"obligatoire","input":"rgb","outputs":[{"file":"result.pgm","type":"gray","label":"Canal extrait"}],"params":[{"name":"channel","label":"Canal","type":"enum","values":["r","g","b"],"default":"r"}]},
{"id":"quantize","label":"Quantification","chapter":1,"summary":"Réduit le nombre de niveaux de gris à 2^bits puis réétale sur 0-255.","status":"obligatoire","input":"any","outputs":[{"file":"result.pgm","type":"gray","label":"Image quantifiée"}],"params":[{"name":"bits","label":"Nombre de bits","type":"int","default":4,"min":1,"max":8,"step":1}]},
{"id":"downsample","label":"Sous-échantillonnage","chapter":1,"summary":"Sous-échantillonne en gardant 1 pixel sur factor (dimensions ceil(w/f) × ceil(h/f)).","status":"obligatoire","input":"any","outputs":[{"file":"result.pgm","type":"gray","label":"Image sous-échantillonnée","geometry":"free"}],"params":[{"name":"factor","label":"Facteur","type":"int","default":2,"min":1,"max":16,"step":1}]}
]
}"#;

fn main() {
    let args: Vec<String> = env::args().collect();
    
    if args.len() < 2 {
        eprintln!("usage: {} <algo> --in <file> --out <dir> [--param k=v]...", args[0]);
        eprintln!("       {} --list", args[0]);
        eprintln!("       {} --help", args[0]);
        eprintln!("       {} selftest", args[0]);
        std::process::exit(2);
    }
    
    match args[1].as_str() {
        "--list" => {
            println!("{}", MANIFEST_JSON);
            return;
        }
        "--help" => {
            println!("Traitimg-m01-rs : Socle I/O, statistiques et conversions (Rust)");
            println!("Voir manifest.json ou --list pour la liste des algorithmes.");
            return;
        }
        "selftest" => {
            std::process::exit(run_selftest());
        }
        _ => {}
    }
    
    // Parsing des arguments
    let algo = &args[1];
    let mut params = HashMap::new();
    let mut in_path = None;
    let mut out_dir = None;
    
    let mut i = 2;
    while i < args.len() {
        match args[i].as_str() {
            "--in" if i + 1 < args.len() => {
                in_path = Some(args[i + 1].clone());
                i += 2;
            }
            "--out" if i + 1 < args.len() => {
                out_dir = Some(args[i + 1].clone());
                i += 2;
            }
            "--param" if i + 1 < args.len() => {
                if let Some((k, v)) = args[i + 1].split_once('=') {
                    params.insert(k.to_string(), v.to_string());
                }
                i += 2;
            }
            _ => {
                eprintln!("unknown argument: {}", args[i]);
                std::process::exit(2);
            }
        }
    }
    
    let in_path = in_path.expect("missing --in");
    let out_dir = out_dir.expect("missing --out");
    
    // Création du dossier de sortie
    fs::create_dir_all(&out_dir).ok();
    
    // Chargement de l'image
    let img = match Image::read(&in_path) {
        Ok(img) => img,
        Err(e) => {
            eprintln!("cannot read {}: {}", in_path, e);
            println!(r#"{{"status":"error","code":3,"message":"cannot read input image"}}"#);
            std::process::exit(3);
        }
    };
    
    // Dispatch de l'algorithme
    let result = match algo.as_str() {
        "info" => algo_info(&img, &out_dir),
        "histogram" => algo_histogram(&img, &out_dir, &params),
        "stats" => algo_stats(&img, &out_dir, &params),
        "gray_from_rgb" => algo_gray_from_rgb(&img, &out_dir),
        "channel_extract" => algo_channel_extract(&img, &out_dir, &params),
        "quantize" => algo_quantize(&img, &out_dir, &params),
        "downsample" => algo_downsample(&img, &out_dir, &params),
        _ => {
            eprintln!("unknown algorithm: {}", algo);
            std::process::exit(2);
        }
    };
    
    match result {
        Ok(_) => println!(r#"{{"status":"ok","outputs":[],"ms":0}}"#),
        Err(e) => {
            println!(r#"{{"status":"error","code":5,"message":"{}"}}"#, e);
            std::process::exit(5);
        }
    }
}

// ==================== ALGORITHMES ====================

fn algo_info(img: &Image, out_dir: &str) -> Result<(), String> {
    let min_val = *img.data.iter().min().unwrap_or(&0);
    let max_val = *img.data.iter().max().unwrap_or(&0);
    
    let json = format!(
        r#"{{
  "width": {},
  "height": {},
  "channels": {},
  "type": "{}",
  "min": {},
  "max": {},
  "size_bytes": {}
}}
"#,
        img.width,
        img.height,
        img.channels,
        if img.channels == 1 { "grayscale" } else { "rgb" },
        min_val,
        max_val,
        img.data.len()
    );
    
    fs::write(Path::new(out_dir).join("info.json"), json)
        .map_err(|e| format!("cannot write info.json: {}", e))
}

fn algo_histogram(img: &Image, out_dir: &str, params: &HashMap<String, String>) -> Result<(), String> {
    let channel = params.get("channel").map(|s| s.as_str()).unwrap_or("gray");
    
    let values = get_channel_values(img, channel)?;
    
    let mut hist = [0usize; 256];
    for &val in &values {
        hist[val as usize] += 1;
    }
    
    let mut cumul = [0usize; 256];
    cumul[0] = hist[0];
    for i in 1..256 {
        cumul[i] = cumul[i - 1] + hist[i];
    }
    
    let hist_str: Vec<String> = hist.iter().map(|n| n.to_string()).collect();
    let cumul_str: Vec<String> = cumul.iter().map(|n| n.to_string()).collect();
    
    let json = format!(
        r#"{{
  "histogram": [
    {}
  ],
  "cumulative": [
    {}
  ]
}}
"#,
        hist_str.join(","),
        cumul_str.join(",")
    );
    
    fs::write(Path::new(out_dir).join("histogram.json"), json)
        .map_err(|e| format!("cannot write histogram.json: {}", e))
}

fn algo_stats(img: &Image, out_dir: &str, params: &HashMap<String, String>) -> Result<(), String> {
    let channel = params.get("channel").map(|s| s.as_str()).unwrap_or("gray");
    
    let mut values = get_channel_values(img, channel)?;
    
    let sum: u64 = values.iter().map(|&v| v as u64).sum();
    let mean = sum as f64 / values.len() as f64;
    
    let min_val = *values.iter().min().unwrap();
    let max_val = *values.iter().max().unwrap();
    
    let variance: f64 = values.iter()
        .map(|&v| {
            let diff = v as f64 - mean;
            diff * diff
        })
        .sum::<f64>() / values.len() as f64;
    let stddev = variance.sqrt();
    
    values.sort_unstable();
    let median = if values.len() % 2 == 0 {
        (values[values.len() / 2 - 1] as f64 + values[values.len() / 2] as f64) / 2.0
    } else {
        values[values.len() / 2] as f64
    };
    
    let json = format!(
        r#"{{
  "mean": {:.2},
  "min": {},
  "max": {},
  "stddev": {:.2},
  "median": {:.2},
  "range": {}
}}
"#,
        mean, min_val, max_val, stddev, median, max_val - min_val
    );
    
    fs::write(Path::new(out_dir).join("stats.json"), json)
        .map_err(|e| format!("cannot write stats.json: {}", e))
}

fn algo_gray_from_rgb(img: &Image, out_dir: &str) -> Result<(), String> {
    let gray = img.to_grayscale();
    gray.write(Path::new(out_dir).join("result.pgm"))
        .map_err(|e| format!("cannot write result.pgm: {}", e))
}

fn algo_channel_extract(img: &Image, out_dir: &str, params: &HashMap<String, String>) -> Result<(), String> {
    let channel = params.get("channel").map(|s| s.as_str()).unwrap_or("r");
    
    let ch_idx = match channel {
        "r" => 0,
        "g" => 1,
        "b" => 2,
        _ => return Err(format!("invalid channel: {}", channel)),
    };
    
    let result = img.extract_channel(ch_idx)
        .map_err(|e| format!("cannot extract channel: {}", e))?;
    
    result.write(Path::new(out_dir).join("result.pgm"))
        .map_err(|e| format!("cannot write result.pgm: {}", e))
}

fn algo_quantize(img: &Image, out_dir: &str, params: &HashMap<String, String>) -> Result<(), String> {
    let bits: u32 = params.get("bits")
        .and_then(|s| s.parse().ok())
        .unwrap_or(4);
    
    if !(1..=8).contains(&bits) {
        return Err("bits must be 1-8".to_string());
    }
    
    let levels = 1u32 << bits;
    let gray = img.to_grayscale();
    
    let mut result = Image::new(gray.width, gray.height, 1);
    
    for y in 0..gray.height {
        for x in 0..gray.width {
            let val = gray.get(x, y, 0) as f64;
            let q = (val / 255.0 * (levels - 1) as f64).round();
            let out_val = (q * 255.0 / (levels - 1) as f64).round();
            result.set(x, y, 0, out_val);
        }
    }
    
    result.write(Path::new(out_dir).join("result.pgm"))
        .map_err(|e| format!("cannot write result.pgm: {}", e))
}

fn algo_downsample(img: &Image, out_dir: &str, params: &HashMap<String, String>) -> Result<(), String> {
    let factor: usize = params.get("factor")
        .and_then(|s| s.parse().ok())
        .unwrap_or(2);
    
    if !(1..=16).contains(&factor) {
        return Err("factor must be 1-16".to_string());
    }
    
    let gray = img.to_grayscale();
    
    let new_w = (gray.width + factor - 1) / factor;
    let new_h = (gray.height + factor - 1) / factor;
    
    let mut result = Image::new(new_w, new_h, 1);
    
    for y in 0..new_h {
        for x in 0..new_w {
            let src_x = (x * factor).min(gray.width - 1);
            let src_y = (y * factor).min(gray.height - 1);
            let val = gray.get(src_x, src_y, 0);
            result.data[y * new_w + x] = val;
        }
    }
    
    result.write(Path::new(out_dir).join("result.pgm"))
        .map_err(|e| format!("cannot write result.pgm: {}", e))
}

// ==================== HELPERS ====================

fn get_channel_values(img: &Image, channel: &str) -> Result<Vec<u8>, String> {
    let mut values = Vec::new();
    
    match channel {
        "gray" => {
            if img.channels == 1 {
                values = img.data.clone();
            } else {
                for y in 0..img.height {
                    for x in 0..img.width {
                        let r = img.get(x, y, 0) as f64;
                        let g = img.get(x, y, 1) as f64;
                        let b = img.get(x, y, 2) as f64;
                        let gray = (0.299 * r + 0.587 * g + 0.114 * b).round().min(255.0) as u8;
                        values.push(gray);
                    }
                }
            }
        }
        "r" => {
            if img.channels != 3 {
                return Err("cannot extract channel from grayscale image".to_string());
            }
            for y in 0..img.height {
                for x in 0..img.width {
                    values.push(img.get(x, y, 0));
                }
            }
        }
        "g" => {
            if img.channels != 3 {
                return Err("cannot extract channel from grayscale image".to_string());
            }
            for y in 0..img.height {
                for x in 0..img.width {
                    values.push(img.get(x, y, 1));
                }
            }
        }
        "b" => {
            if img.channels != 3 {
                return Err("cannot extract channel from grayscale image".to_string());
            }
            for y in 0..img.height {
                for x in 0..img.width {
                    values.push(img.get(x, y, 2));
                }
            }
        }
        _ => return Err(format!("invalid channel: {}", channel)),
    }
    
    Ok(values)
}

fn run_selftest() -> i32 {
    eprintln!("selftest: creating test image...");
    
    let mut test = Image::new(4, 4, 1);
    for i in 0..16 {
        test.data[i] = (i * 16) as u8;
    }
    
    if let Err(e) = test.write("/tmp/test_m01_rs.pgm") {
        eprintln!("selftest FAIL: cannot write: {}", e);
        return 1;
    }
    
    let test2 = match Image::read("/tmp/test_m01_rs.pgm") {
        Ok(img) => img,
        Err(e) => {
            eprintln!("selftest FAIL: cannot read back: {}", e);
            return 1;
        }
    };
    
    if test2.width != 4 || test2.height != 4 || test2.channels != 1 {
        eprintln!("selftest FAIL: dimensions mismatch");
        return 1;
    }
    
    if test.data != test2.data {
        eprintln!("selftest FAIL: content mismatch");
        return 1;
    }
    
    std::fs::remove_file("/tmp/test_m01_rs.pgm").ok();
    eprintln!("selftest OK: all checks passed");
    0
}
