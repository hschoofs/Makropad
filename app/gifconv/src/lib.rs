//! Bilder und GIFs fuer das runde 240x240-Display aufbereiten.
//!
//! - Animierte GIFs und Standbilder (PNG, JPG, WebP) werden gelesen und auf Schwarz gelegt
//! - "Fuellen": mittig auf 240x240 zuschneiden; "Einpassen": ganz zeigen, Rest schwarz
//! - Kodierung als GIF; ab dem zweiten Frame nur der geaenderte Bereich, unveraenderte Pixel
//!   transparent (Entsorgung "Keep") - das spart oft mehr als die Haelfte der Dateigroesse
//! - Ist die Datei zu gross, wird jeder zweite Frame weggelassen (Dauer bleibt gleich)
//!
//! Laeuft im Browser als WebAssembly (Schnittstelle im Modul `wasm` unten).

use image::codecs::gif::GifDecoder;
use image::imageops::{self, FilterType};
use image::{AnimationDecoder, ImageFormat, ImageReader, Rgba, RgbaImage};
use std::io::Cursor;

pub const SIZE: u32 = 240;
/// Mehr Frames werden nicht gelesen (Speicher und Zeit)
const MAX_FRAMES: usize = 1500;
/// So oft darf die Frame-Zahl halbiert werden, um unter die Groessengrenze zu kommen
const MAX_REDUCTIONS: u32 = 4;
/// Geschwindigkeit der Farbreduktion (1 = beste Qualitaet, 30 = schnellste); 10 = Standard
const QUANTIZE_SPEED: i32 = 10;

#[derive(Clone, Copy, PartialEq)]
pub enum Fit {
    /// Display ganz ausfuellen, Raender abschneiden
    Cover,
    /// Ganzes Bild zeigen, Rest schwarz
    Contain,
}

struct SourceFrame {
    image: RgbaImage, // 240x240, deckend
    delay_ms: u32,
}

pub struct Converted {
    pub data: Vec<u8>,
    pub frames: usize,
    pub duration_ms: u32,
    /// Frames wurden weggelassen, um die Groessengrenze einzuhalten
    pub reduced: bool,
}

/// input: Inhalt der Bilddatei (GIF, PNG, JPG, WebP)
pub fn convert(input: &[u8], fit: Fit, max_bytes: usize) -> Result<Converted, String> {
    let mut frames = read_frames(input, fit)?;
    if frames.is_empty() {
        return Err("Die Datei enthält keine Bilder.".into());
    }
    let mut reduced = false;
    for attempt in 0..=MAX_REDUCTIONS {
        let data = encode(&frames)?;
        if data.len() <= max_bytes {
            let duration_ms = frames.iter().map(|f| f.delay_ms).sum();
            return Ok(Converted { data, frames: frames.len(), duration_ms, reduced });
        }
        if attempt == MAX_REDUCTIONS || frames.len() < 2 {
            break;
        }
        frames = halve(frames);
        reduced = true;
    }
    Err(format!(
        "Auch verkleinert ist das GIF größer als {} MB. Bitte ein kürzeres GIF wählen.",
        max_bytes / (1024 * 1024)
    ))
}

fn read_frames(input: &[u8], fit: Fit) -> Result<Vec<SourceFrame>, String> {
    let reader = ImageReader::new(Cursor::new(input))
        .with_guessed_format()
        .map_err(|e| format!("Datei lässt sich nicht lesen: {e}"))?;

    if reader.format() == Some(ImageFormat::Gif) {
        let decoder = GifDecoder::new(Cursor::new(input)).map_err(|e| format!("Ungültiges GIF: {e}"))?;
        let mut frames = Vec::new();
        // Frame fuer Frame verkleinern, damit grosse GIFs nicht komplett im Speicher landen
        for frame in decoder.into_frames().take(MAX_FRAMES) {
            let frame = frame.map_err(|e| format!("Fehler im GIF: {e}"))?;
            let (numer, denom) = frame.delay().numer_denom_ms();
            let ms = if denom == 0 { 0 } else { numer / denom };
            // Wie Browser: 0 bzw. 10 ms Verzoegerung gelten als 100 ms
            let delay_ms = if ms < 20 { 100 } else { ms };
            frames.push(SourceFrame { image: fit_image(&frame.into_buffer(), fit), delay_ms });
        }
        return Ok(frames);
    }

    let image = reader.decode().map_err(|e| format!("Bildformat wird nicht unterstützt: {e}"))?;
    Ok(vec![SourceFrame { image: fit_image(&image.to_rgba8(), fit), delay_ms: 1000 }])
}

/// Auf 240x240 bringen und auf schwarzen Hintergrund legen
fn fit_image(src: &RgbaImage, fit: Fit) -> RgbaImage {
    let (w, h) = (src.width().max(1) as f32, src.height().max(1) as f32);
    let target = SIZE as f32;
    let scale = match fit {
        Fit::Cover => (target / w).max(target / h),
        Fit::Contain => (target / w).min(target / h),
    };
    let new_w = ((w * scale).round() as u32).max(1);
    let new_h = ((h * scale).round() as u32).max(1);
    let resized = imageops::resize(src, new_w, new_h, FilterType::CatmullRom);

    let mut out = RgbaImage::from_pixel(SIZE, SIZE, Rgba([0, 0, 0, 255]));
    let x = (SIZE as i64 - new_w as i64) / 2;
    let y = (SIZE as i64 - new_h as i64) / 2;
    imageops::overlay(&mut out, &resized, x, y);
    // overlay mischt mit Transparenz; zur Sicherheit alles deckend machen
    for p in out.pixels_mut() {
        p.0[3] = 255;
    }
    out
}

/// Jeden zweiten Frame weglassen; die Verzoegerungen werden zusammengefasst
fn halve(frames: Vec<SourceFrame>) -> Vec<SourceFrame> {
    let mut out: Vec<SourceFrame> = Vec::with_capacity(frames.len() / 2 + 1);
    for (i, frame) in frames.into_iter().enumerate() {
        if i % 2 == 0 {
            out.push(frame);
        } else if let Some(last) = out.last_mut() {
            last.delay_ms += frame.delay_ms;
        }
    }
    out
}

/// Ein Frame, wie er in die Datei geschrieben wird
struct OutFrame {
    left: u32,
    top: u32,
    image: RgbaImage, // Ausschnitt; unveraenderte Pixel transparent
    delay_ms: u32,
}

fn encode(frames: &[SourceFrame]) -> Result<Vec<u8>, String> {
    let mut out_frames: Vec<OutFrame> = Vec::with_capacity(frames.len());
    let mut previous: Option<&RgbaImage> = None;

    for frame in frames {
        match previous {
            None => out_frames.push(OutFrame { left: 0, top: 0, image: frame.image.clone(), delay_ms: frame.delay_ms }),
            Some(prev) => match changed_area(prev, &frame.image) {
                // Nichts geaendert: nur die Anzeigedauer des vorigen Frames verlaengern
                None => {
                    if let Some(last) = out_frames.last_mut() {
                        last.delay_ms += frame.delay_ms;
                    }
                }
                Some((x0, y0, x1, y1)) => {
                    let mut part = RgbaImage::new(x1 - x0 + 1, y1 - y0 + 1);
                    for (x, y, p) in part.enumerate_pixels_mut() {
                        let cur = frame.image.get_pixel(x0 + x, y0 + y);
                        let old = prev.get_pixel(x0 + x, y0 + y);
                        *p = if cur == old { Rgba([0, 0, 0, 0]) } else { *cur };
                    }
                    out_frames.push(OutFrame { left: x0, top: y0, image: part, delay_ms: frame.delay_ms });
                }
            },
        }
        previous = Some(&frame.image);
    }

    let mut data = Vec::new();
    {
        let mut encoder = gif::Encoder::new(&mut data, SIZE as u16, SIZE as u16, &[]).map_err(|e| e.to_string())?;
        encoder.set_repeat(gif::Repeat::Infinite).map_err(|e| e.to_string())?;
        for f in &mut out_frames {
            let (w, h) = (f.image.width() as u16, f.image.height() as u16);
            let mut frame = gif::Frame::from_rgba_speed(w, h, &mut f.image, QUANTIZE_SPEED);
            frame.left = f.left as u16;
            frame.top = f.top as u16;
            frame.delay = ((f.delay_ms + 5) / 10).clamp(2, u16::MAX as u32) as u16; // Hundertstelsekunden
            frame.dispose = gif::DisposalMethod::Keep;
            encoder.write_frame(&frame).map_err(|e| e.to_string())?;
        }
    } // Encoder schreibt beim Beenden das Dateiende
    Ok(data)
}

/// Kleinstes Rechteck (x0, y0, x1, y1), in dem sich Pixel unterscheiden; None = identisch
fn changed_area(a: &RgbaImage, b: &RgbaImage) -> Option<(u32, u32, u32, u32)> {
    let (mut x0, mut y0, mut x1, mut y1) = (u32::MAX, u32::MAX, 0, 0);
    for (x, y, p) in b.enumerate_pixels() {
        if a.get_pixel(x, y) != p {
            x0 = x0.min(x);
            y0 = y0.min(y);
            x1 = x1.max(x);
            y1 = y1.max(y);
        }
    }
    (x0 != u32::MAX).then_some((x0, y0, x1, y1))
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Nicht quadratisches Standbild mit vielen Farben: Farbreduktion und Zuschnitt
    #[test]
    fn photo_like_png() {
        let img = RgbaImage::from_fn(400, 300, |x, y| Rgba([(x * 255 / 399) as u8, (y * 255 / 299) as u8, 128, 255]));
        let mut png = Vec::new();
        img.write_to(&mut Cursor::new(&mut png), ImageFormat::Png).unwrap();
        for fit in [Fit::Cover, Fit::Contain] {
            let converted = convert(&png, fit, 4 * 1024 * 1024).unwrap();
            let decoded = image::load_from_memory(&converted.data).unwrap().to_rgba8();
            assert_eq!(decoded.dimensions(), (SIZE, SIZE));
            let expected = fit_image(&img, fit);
            let diff: u64 = decoded
                .pixels()
                .zip(expected.pixels())
                .map(|(a, b)| (0..3).map(|c| (a.0[c] as i32 - b.0[c] as i32).unsigned_abs() as u64).sum::<u64>())
                .sum();
            let mean = diff as f64 / (SIZE * SIZE * 3) as f64;
            println!("Verlauf {}: {} KB, mittlere Abweichung {:.1}", if fit == Fit::Cover { "Fuellen" } else { "Einpassen" }, converted.data.len() / 1024, mean);
            assert!(mean < 12.0);
        }
        // Einpassen: 400x300 -> 240x180, oben und unten je 30 px schwarz
        let contain = image::load_from_memory(&convert(&png, Fit::Contain, 4 << 20).unwrap().data).unwrap().to_rgba8();
        assert_eq!(contain.get_pixel(120, 5).0[..3], [0, 0, 0]);
        assert_ne!(contain.get_pixel(120, 120).0[..3], [0, 0, 0]);
    }

    /// Wandelt die GIFs aus data/gifs um und prueft, ob die dekodierten Frames dem Original entsprechen
    /// (deckt Fehler bei Ausschnitten/Transparenz auf). Aufruf: cargo test -- --nocapture
    #[test]
    fn roundtrip_test_gifs() {
        let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../data/gifs");
        let Ok(entries) = std::fs::read_dir(&dir) else { return };
        for entry in entries.flatten() {
            let path = entry.path();
            if path.extension().and_then(|e| e.to_str()) != Some("gif") {
                continue;
            }
            let input = std::fs::read(&path).unwrap();
            let source = read_frames(&input, Fit::Cover).unwrap();
            let start = std::time::Instant::now();
            let converted = convert(&input, Fit::Cover, 4 * 1024 * 1024).unwrap();
            let elapsed = start.elapsed();

            let decoder = GifDecoder::new(std::io::Cursor::new(&converted.data)).unwrap();
            let decoded: Vec<RgbaImage> =
                decoder.into_frames().map(|f| f.unwrap().into_buffer()).collect();
            // Gleiche Frames werden zusammengefasst: jeden dekodierten Frame mit dem passenden Quell-Frame vergleichen
            let mut worst = 0.0f64;
            let mut src_index = 0;
            for frame in &decoded {
                let src = &source[src_index].image;
                let diff: u64 = frame
                    .pixels()
                    .zip(src.pixels())
                    .map(|(a, b)| (0..3).map(|c| (a.0[c] as i32 - b.0[c] as i32).unsigned_abs() as u64).sum::<u64>())
                    .sum();
                let mean = diff as f64 / (SIZE * SIZE * 3) as f64;
                worst = worst.max(mean);
                // naechsten Quell-Frame suchen, der sich vom aktuellen unterscheidet
                src_index += 1;
                while src_index < source.len() && changed_area(&source[src_index - 1].image, &source[src_index].image).is_none() {
                    src_index += 1;
                }
                if src_index >= source.len() {
                    break;
                }
            }
            println!(
                "{}: {} -> {} Frames, {} KB -> {} KB in {:?}, groesste mittlere Abweichung {:.1}",
                path.file_name().unwrap().to_string_lossy(),
                source.len(),
                decoded.len(),
                input.len() / 1024,
                converted.data.len() / 1024,
                elapsed,
                worst
            );
            assert!(worst < 12.0, "Frames weichen zu stark ab");
        }
    }
}

/// Schnittstelle fuer den Browser (ohne wasm-bindgen): JavaScript legt die Eingabe mit gc_alloc in den
/// Speicher, ruft gc_convert auf und liest das Ergebnis ueber die gc_result_*-Funktionen aus.
#[cfg(target_arch = "wasm32")]
mod wasm {
    use super::{Fit, convert};
    use std::sync::Mutex;

    struct Output {
        data: Vec<u8>,
        error: String,
        frames: u32,
        duration_ms: u32,
        reduced: bool,
    }

    static OUTPUT: Mutex<Output> =
        Mutex::new(Output { data: Vec::new(), error: String::new(), frames: 0, duration_ms: 0, reduced: false });

    /// Speicher fuer die Eingabe reservieren
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_alloc(len: usize) -> *mut u8 {
        let mut buffer = Vec::<u8>::with_capacity(len);
        let ptr = buffer.as_mut_ptr();
        std::mem::forget(buffer);
        ptr
    }

    /// Mit gc_alloc reservierten Speicher freigeben
    ///
    /// # Safety
    /// ptr und len muessen von gc_alloc stammen.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn gc_free(ptr: *mut u8, len: usize) {
        drop(unsafe { Vec::from_raw_parts(ptr, 0, len) });
    }

    /// fit: 0 = Fuellen, 1 = Einpassen. Rueckgabe: 1 = erfolgreich, 0 = Fehler (gc_error_*)
    ///
    /// # Safety
    /// ptr/len muessen einen mit gc_alloc reservierten, beschriebenen Bereich bezeichnen.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn gc_convert(ptr: *const u8, len: usize, fit: u32, max_bytes: u32) -> u32 {
        let input = unsafe { std::slice::from_raw_parts(ptr, len) };
        let fit = if fit == 1 { Fit::Contain } else { Fit::Cover };
        let mut out = OUTPUT.lock().unwrap();
        match convert(input, fit, max_bytes as usize) {
            Ok(c) => {
                out.data = c.data;
                out.error.clear();
                out.frames = c.frames as u32;
                out.duration_ms = c.duration_ms;
                out.reduced = c.reduced;
                1
            }
            Err(e) => {
                out.data = Vec::new();
                out.error = e;
                0
            }
        }
    }

    #[unsafe(no_mangle)]
    pub extern "C" fn gc_result_ptr() -> *const u8 {
        OUTPUT.lock().unwrap().data.as_ptr()
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_result_len() -> usize {
        OUTPUT.lock().unwrap().data.len()
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_result_frames() -> u32 {
        OUTPUT.lock().unwrap().frames
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_result_duration_ms() -> u32 {
        OUTPUT.lock().unwrap().duration_ms
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_result_reduced() -> u32 {
        OUTPUT.lock().unwrap().reduced as u32
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_error_ptr() -> *const u8 {
        OUTPUT.lock().unwrap().error.as_ptr()
    }
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_error_len() -> usize {
        OUTPUT.lock().unwrap().error.len()
    }
    /// Ergebnis freigeben (grosse GIFs belegen sonst bis zur naechsten Umwandlung Speicher)
    #[unsafe(no_mangle)]
    pub extern "C" fn gc_clear() {
        let mut out = OUTPUT.lock().unwrap();
        out.data = Vec::new();
        out.error = String::new();
    }
}
