/// Module de lecture/écriture d'images PGM/PPM
use std::fs::File;
use std::io::{self, BufRead, BufReader, Read, Write};
use std::path::Path;

#[derive(Debug, Clone)]
pub struct Image {
    pub width: usize,
    pub height: usize,
    pub channels: usize,
    pub data: Vec<u8>,
}

impl Image {
    /// Crée une nouvelle image
    pub fn new(width: usize, height: usize, channels: usize) -> Self {
        let size = width * height * channels;
        Image {
            width,
            height,
            channels,
            data: vec![0; size],
        }
    }

    /// Récupère un pixel (avec vérification des bornes)
    pub fn get(&self, x: usize, y: usize, ch: usize) -> u8 {
        if x >= self.width || y >= self.height || ch >= self.channels {
            return 0;
        }
        self.data[(y * self.width + x) * self.channels + ch]
    }

    /// Définit un pixel (avec clamping 0-255)
    pub fn set(&mut self, x: usize, y: usize, ch: usize, value: f64) {
        if x >= self.width || y >= self.height || ch >= self.channels {
            return;
        }
        let clamped = value.round().max(0.0).min(255.0) as u8;
        self.data[(y * self.width + x) * self.channels + ch] = clamped;
    }

    /// Lit une image depuis un fichier PGM/PPM
    pub fn read<P: AsRef<Path>>(path: P) -> io::Result<Self> {
        let file = File::open(path)?;
        let mut reader = BufReader::new(file);
        
        // Lecture du magic number
        let mut line = String::new();
        reader.read_line(&mut line)?;
        let magic = line.trim();
        
        let channels = match magic {
            "P5" | "P2" => 1,
            "P6" | "P3" => 3,
            _ => return Err(io::Error::new(io::ErrorKind::InvalidData, "Format non supporté")),
        };
        
        // Lecture des dimensions (en sautant les commentaires)
        let (width, height, maxval) = Self::read_header(&mut reader)?;
        
        if maxval > 255 {
            return Err(io::Error::new(io::ErrorKind::InvalidData, "Maxval > 255 non supporté"));
        }
        
        let mut img = Image::new(width, height, channels);
        
        // Lecture des données
        if magic == "P5" || magic == "P6" {
            // Format binaire
            use std::io::Read;
            reader.read_exact(&mut img.data)?;
        } else {
            // Format ASCII
            let text = {
                let mut s = String::new();
                reader.read_to_string(&mut s)?;
                s
            };
            
            let values: Vec<u8> = text
                .split_whitespace()
                .filter_map(|s| s.parse::<u8>().ok())
                .collect();
            
            if values.len() != img.data.len() {
                return Err(io::Error::new(io::ErrorKind::InvalidData, "Données incomplètes"));
            }
            
            img.data.copy_from_slice(&values);
        }
        
        Ok(img)
    }

    /// Écrit l'image dans un fichier (format binaire P5/P6)
    pub fn write<P: AsRef<Path>>(&self, path: P) -> io::Result<()> {
        let mut file = File::create(path)?;
        
        let magic = if self.channels == 1 { "P5" } else { "P6" };
        writeln!(file, "{}", magic)?;
        writeln!(file, "{} {}", self.width, self.height)?;
        writeln!(file, "255")?;
        file.write_all(&self.data)?;
        
        Ok(())
    }

    /// Lit l'en-tête (dimensions et maxval) en sautant les commentaires
    fn read_header<R: BufRead>(reader: &mut R) -> io::Result<(usize, usize, usize)> {
        let mut line = String::new();
        let mut tokens = Vec::new();
        
        while tokens.len() < 3 {
            line.clear();
            reader.read_line(&mut line)?;
            
            // Ignorer les commentaires
            if let Some(pos) = line.find('#') {
                line.truncate(pos);
            }
            
            tokens.extend(
                line.split_whitespace()
                    .filter_map(|s| s.parse::<usize>().ok())
            );
        }
        
        Ok((tokens[0], tokens[1], tokens[2]))
    }

    /// Convertit une image RGB en niveaux de gris (BT.601)
    pub fn to_grayscale(&self) -> Self {
        if self.channels == 1 {
            return self.clone();
        }
        
        let mut gray = Image::new(self.width, self.height, 1);
        
        for y in 0..self.height {
            for x in 0..self.width {
                let r = self.get(x, y, 0) as f64;
                let g = self.get(x, y, 1) as f64;
                let b = self.get(x, y, 2) as f64;
                
                let gray_val = 0.299 * r + 0.587 * g + 0.114 * b;
                gray.set(x, y, 0, gray_val);
            }
        }
        
        gray
    }

    /// Extrait un canal d'une image RGB
    pub fn extract_channel(&self, channel: usize) -> io::Result<Self> {
        if self.channels != 3 {
            return Err(io::Error::new(io::ErrorKind::InvalidInput, "Image doit être RGB"));
        }
        if channel >= 3 {
            return Err(io::Error::new(io::ErrorKind::InvalidInput, "Canal invalide"));
        }
        
        let mut result = Image::new(self.width, self.height, 1);
        
        for y in 0..self.height {
            for x in 0..self.width {
                let val = self.get(x, y, channel);
                result.data[y * self.width + x] = val;
            }
        }
        
        Ok(result)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_new_image() {
        let img = Image::new(10, 20, 3);
        assert_eq!(img.width, 10);
        assert_eq!(img.height, 20);
        assert_eq!(img.channels, 3);
        assert_eq!(img.data.len(), 10 * 20 * 3);
    }

    #[test]
    fn test_set_get() {
        let mut img = Image::new(5, 5, 1);
        img.set(2, 3, 0, 128.0);
        assert_eq!(img.get(2, 3, 0), 128);
    }

    #[test]
    fn test_clamping() {
        let mut img = Image::new(5, 5, 1);
        img.set(0, 0, 0, -10.0);
        assert_eq!(img.get(0, 0, 0), 0);
        img.set(0, 0, 0, 300.0);
        assert_eq!(img.get(0, 0, 0), 255);
    }
}
