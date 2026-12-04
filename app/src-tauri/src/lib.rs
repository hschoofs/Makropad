mod device;
mod gifconv;
mod gifs;

use device::{Device, Status, REQUEST_TIMEOUT};
use gifs::{GifStore, GifStoreState};
use serde_json::Value;
use std::sync::Arc;
use std::time::Duration;
use tauri::{Manager, State};

type DeviceState = Arc<Device>;

/// Aktueller Verbindungsstatus (Aenderungen kommen zusaetzlich als Ereignis "device-status")
#[tauri::command]
fn device_status(device: State<DeviceState>) -> Status {
    device.status()
}

/// Verbindung trennen (Port freigeben, z. B. fuer Flashen oder den seriellen Monitor) bzw. wieder suchen
#[tauri::command]
fn device_set_paused(device: State<DeviceState>, paused: bool) {
    device.set_paused(paused);
}

/// Beliebigen Protokollbefehl senden und die Antwort zurueckgeben
#[tauri::command]
async fn device_request(
    device: State<'_, DeviceState>,
    cmd: String,
    params: Option<Value>,
    timeout_ms: Option<u64>,
) -> Result<Value, String> {
    let device = device.inner().clone();
    let timeout = timeout_ms.map(Duration::from_millis).unwrap_or(REQUEST_TIMEOUT);
    tauri::async_runtime::spawn_blocking(move || device.request(&cmd, params.unwrap_or(Value::Null), timeout))
        .await
        .map_err(|e| e.to_string())?
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .setup(|app| {
            let device = Device::start(app.handle().clone());
            app.manage(device);
            app.manage(GifStoreState::new(GifStore::default()));
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            device_status,
            device_set_paused,
            device_request,
            gifs::gif_prepare,
            gifs::gif_prepared_data,
            gifs::gif_discard,
            gifs::gif_upload,
            gifs::gif_read,
            gifs::gif_cached,
            gifs::gif_cache_prune,
        ])
        .run(tauri::generate_context!())
        .expect("Fehler beim Starten der App");
}
