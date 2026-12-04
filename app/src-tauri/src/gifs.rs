//! GIF-Befehle fuer die Oberflaeche: aufbereiten, Vorschau, hochladen, vom Geraet lesen.
//! Die aufbereiteten Daten bleiben im Rust-Teil (keine grossen Datenmengen durch die Oberflaeche),
//! die Oberflaeche bekommt nur eine Kennung.

use crate::device::{Device, REQUEST_TIMEOUT};
use crate::gifconv::{self, Fit};
use base64::engine::general_purpose::STANDARD as BASE64;
use base64::Engine;
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::{HashMap, HashSet, VecDeque};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;
use tauri::ipc::Response;
use tauri::{AppHandle, Emitter, Manager, State};

/// Bloecke, die gleichzeitig unterwegs sind (Empfangspuffer des Geraets: 16 KB, ein Block ca. 5,5 KB)
const IN_FLIGHT: usize = 2;
const DEFAULT_CHUNK: usize = 4096;
const END_TIMEOUT: Duration = Duration::from_secs(15);

#[derive(Default)]
pub struct GifStore {
    prepared: Mutex<HashMap<u32, Vec<u8>>>,
    next_id: AtomicU32,
}

pub type GifStoreState = Arc<GifStore>;
type DeviceState = Arc<Device>;

#[derive(Serialize)]
pub struct PreparedGif {
    id: u32,
    /// Vorgeschlagener Dateiname auf dem Geraet
    name: String,
    frames: usize,
    duration_ms: u32,
    bytes: usize,
    original_bytes: u64,
    reduced: bool,
}

#[derive(Clone, Serialize)]
struct UploadProgress {
    id: u32,
    sent: usize,
    total: usize,
}

// ---------------------------------------------------------------- Vorschau-Zwischenspeicher
// GIFs vom Geraet werden im Cache-Ordner der App abgelegt, damit sie nicht bei jedem Start
// erneut uebertragen werden muessen. Schluessel: Name (ohne Gross-/Kleinschreibung, wie FAT) + Groesse.

#[derive(Deserialize)]
pub struct GifKey {
    name: String,
    size: usize,
}

fn cache_dir(app: &AppHandle) -> Option<PathBuf> {
    Some(app.path().app_cache_dir().ok()?.join("gif-previews"))
}

/// FNV-1a: stabil ueber Programmversionen hinweg (anders als der Hasher der Standardbibliothek)
fn fnv1a(text: &str) -> u64 {
    text.bytes().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ b as u64).wrapping_mul(0x0100_0000_01b3))
}

fn cache_file_name(name: &str, size: usize) -> String {
    format!("{:016x}-{size}.gif", fnv1a(&name.to_lowercase()))
}

fn cache_read(app: &AppHandle, name: &str, size: usize) -> Option<Vec<u8>> {
    let data = std::fs::read(cache_dir(app)?.join(cache_file_name(name, size))).ok()?;
    (data.len() == size).then_some(data)
}

fn cache_write(app: &AppHandle, name: &str, data: &[u8]) {
    let Some(dir) = cache_dir(app) else { return };
    if std::fs::create_dir_all(&dir).is_err() {
        return;
    }
    // Erst unter anderem Namen schreiben: ein abgebrochener Schreibvorgang hinterlaesst keine halbe Datei
    let target = dir.join(cache_file_name(name, data.len()));
    let temp = target.with_extension("tmp");
    if std::fs::write(&temp, data).is_ok() {
        let _ = std::fs::rename(&temp, &target);
    }
}

fn file_names_in(dir: &Path) -> Vec<String> {
    std::fs::read_dir(dir)
        .map(|entries| entries.flatten().filter_map(|e| e.file_name().into_string().ok()).collect())
        .unwrap_or_default()
}

/// Vorschau aus dem Zwischenspeicher; leer, wenn nicht vorhanden
#[tauri::command]
pub fn gif_cached(app: AppHandle, name: String, size: usize) -> Response {
    Response::new(cache_read(&app, &name, size).unwrap_or_default())
}

/// Alles loeschen, was nicht mehr auf dem Geraet liegt
#[tauri::command]
pub fn gif_cache_prune(app: AppHandle, keep: Vec<GifKey>) {
    let Some(dir) = cache_dir(&app) else { return };
    let keep: HashSet<String> = keep.iter().map(|k| cache_file_name(&k.name, k.size)).collect();
    for file in file_names_in(&dir) {
        if !keep.contains(&file) {
            let _ = std::fs::remove_file(dir.join(file));
        }
    }
}

fn chunk_size(device: &Device) -> usize {
    device
        .status()
        .info
        .and_then(|i| i.get("chunk_max").and_then(Value::as_u64))
        .map(|n| n as usize)
        .unwrap_or(DEFAULT_CHUNK)
}

/// Datei lesen und fuer das Display aufbereiten. fit: "cover" oder "contain"
#[tauri::command]
pub async fn gif_prepare(
    store: State<'_, GifStoreState>,
    path: String,
    fit: String,
    max_bytes: usize,
) -> Result<PreparedGif, String> {
    let store = store.inner().clone();
    tauri::async_runtime::spawn_blocking(move || {
        let path = PathBuf::from(path);
        let fit = if fit == "contain" { Fit::Contain } else { Fit::Cover };
        let original_bytes = std::fs::metadata(&path).map(|m| m.len()).unwrap_or(0);
        let converted = gifconv::convert(&path, fit, max_bytes)?;
        let id = store.next_id.fetch_add(1, Ordering::SeqCst) + 1;
        let info = PreparedGif {
            id,
            name: gifconv::device_file_name(&path),
            frames: converted.frames,
            duration_ms: converted.duration_ms,
            bytes: converted.data.len(),
            original_bytes,
            reduced: converted.reduced,
        };
        store.prepared.lock().unwrap().insert(id, converted.data);
        Ok(info)
    })
    .await
    .map_err(|e| e.to_string())?
}

/// Aufbereitete Daten fuer die Vorschau
#[tauri::command]
pub fn gif_prepared_data(store: State<GifStoreState>, id: u32) -> Result<Response, String> {
    let data = store.prepared.lock().unwrap().get(&id).cloned().ok_or("not_found")?;
    Ok(Response::new(data))
}

#[tauri::command]
pub fn gif_discard(store: State<GifStoreState>, id: u32) {
    store.prepared.lock().unwrap().remove(&id);
}

/// Aufbereitetes GIF unter 'name' auf das Geraet laden. Fortschritt als Ereignis "gif-upload-progress".
#[tauri::command]
pub async fn gif_upload(
    app: AppHandle,
    store: State<'_, GifStoreState>,
    device: State<'_, DeviceState>,
    id: u32,
    name: String,
) -> Result<(), String> {
    let data = store.prepared.lock().unwrap().get(&id).cloned().ok_or("not_found")?;
    let device = device.inner().clone();
    let store = store.inner().clone();
    tauri::async_runtime::spawn_blocking(move || {
        let total = data.len();
        let chunk = chunk_size(&device);
        device.request("upload_begin", json!({"name": name, "size": total}), REQUEST_TIMEOUT)?;

        // Immer mehrere Bloecke unterwegs: das Geraet schreibt einen, waehrend der naechste ankommt
        let mut in_flight = VecDeque::new();
        let mut confirmed = 0usize;
        for part in data.chunks(chunk) {
            let pending = device.send("upload_chunk", json!({"data": BASE64.encode(part)}))?;
            in_flight.push_back((pending, part.len()));
            if in_flight.len() >= IN_FLIGHT {
                let (pending, len) = in_flight.pop_front().unwrap();
                device.wait(pending, REQUEST_TIMEOUT)?;
                confirmed += len;
                let _ = app.emit("gif-upload-progress", UploadProgress { id, sent: confirmed, total });
            }
        }
        while let Some((pending, len)) = in_flight.pop_front() {
            device.wait(pending, REQUEST_TIMEOUT)?;
            confirmed += len;
            let _ = app.emit("gif-upload-progress", UploadProgress { id, sent: confirmed, total });
        }
        device.request("upload_end", json!({}), END_TIMEOUT)?;
        cache_write(&app, &name, &data);
        store.prepared.lock().unwrap().remove(&id);
        Ok(())
    })
    .await
    .map_err(|e| e.to_string())?
}

/// Datei vom Geraet lesen (fuer die Vorschau in der Liste); landet danach im Zwischenspeicher
#[tauri::command]
pub async fn gif_read(app: AppHandle, device: State<'_, DeviceState>, name: String) -> Result<Response, String> {
    let device = device.inner().clone();
    tauri::async_runtime::spawn_blocking(move || {
        let decode = |res: &Value| -> Result<Vec<u8>, String> {
            BASE64.decode(res.get("data").and_then(Value::as_str).unwrap_or("")).map_err(|e| e.to_string())
        };
        let first = device.request("read", json!({"name": name, "offset": 0}), REQUEST_TIMEOUT)?;
        let size = first.get("size").and_then(Value::as_u64).unwrap_or(0) as usize;
        let mut data = decode(&first)?;
        let step = data.len().max(1);

        let mut offsets: VecDeque<usize> = (data.len()..size).step_by(step).collect();
        let mut in_flight = VecDeque::new();
        while !offsets.is_empty() || !in_flight.is_empty() {
            while in_flight.len() < IN_FLIGHT + 1 {
                let Some(offset) = offsets.pop_front() else { break };
                in_flight.push_back(device.send("read", json!({"name": name, "offset": offset}))?);
            }
            if let Some(pending) = in_flight.pop_front() {
                let res = device.wait(pending, REQUEST_TIMEOUT)?;
                let part = decode(&res)?;
                if part.is_empty() {
                    break;
                }
                data.extend_from_slice(&part);
            }
        }
        data.truncate(size);
        if data.len() == size {
            cache_write(&app, &name, &data);
        }
        Ok(Response::new(data))
    })
    .await
    .map_err(|e| e.to_string())?
}
