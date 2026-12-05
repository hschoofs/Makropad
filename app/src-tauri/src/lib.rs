mod serial;

use serial::{Serial, SerialState};
use tauri::Manager;

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .setup(|app| {
            app.manage(SerialState::new(Serial::default()));
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            serial::serial_ports,
            serial::serial_open,
            serial::serial_write,
            serial::serial_close,
        ])
        .run(tauri::generate_context!())
        .expect("Fehler beim Starten der App");
}
