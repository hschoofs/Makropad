//! Serielle Ports fuer die Oberflaeche (Desktop-App). Gegenstueck zur Web Serial API im Browser:
//! Der Rust-Teil oeffnet nur den Port und reicht Zeilen durch; Protokoll, Ping und Wiederverbinden
//! erledigt die Oberflaeche (gemeinsam mit der Web-App).
//!
//! Lesen und Schreiben erledigt je Port ein einziger Thread, abwechselnd und in kleinen Stuecken.
//! Unter Windows laufen Lese- und Schreibzugriffe auf denselben Port nacheinander: wuerde ein
//! anderer Thread einen grossen Block schreiben, koennte waehrenddessen niemand die Antworten
//! abholen - Geraet und App warteten dann gegenseitig aufeinander.

use serde::Serialize;
use std::collections::{HashMap, VecDeque};
use std::io::{ErrorKind, Read, Write};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::Duration;
use tauri::{AppHandle, Emitter, State};

const ESPRESSIF_VID: u16 = 0x303A;
const BAUD_RATE: u32 = 115_200;
/// Lesen: kurz, damit zwischen zwei Lesevorgaengen ausstehende Daten geschrieben werden
const READ_TIMEOUT: Duration = Duration::from_millis(5);
/// Schreiben: lang. Laeuft ein Schreibvorgang unter Windows ab, ist unklar, wie viel davon schon
/// gesendet wurde (erneutes Senden verdoppelt Bytes). Das Geraet nimmt Daten zuegig an, nur
/// waehrend es den Flash beschreibt, kurz nicht.
const WRITE_TIMEOUT: Duration = Duration::from_secs(2);
/// So viel wird am Stueck geschrieben, bevor wieder gelesen wird
const WRITE_SLICE: usize = 1024;

#[derive(Default)]
pub struct Serial {
    links: Mutex<HashMap<u32, Arc<Link>>>,
}

pub type SerialState = Arc<Serial>;

#[derive(Default)]
struct Link {
    outbox: Mutex<VecDeque<u8>>,
    closing: AtomicBool,
}

#[derive(Serialize)]
pub struct PortInfo {
    id: String,
    label: String,
    /// USB-Produktname "Makropad" (sonst nur Espressif-Kennung)
    named: bool,
}

#[derive(Clone, Serialize)]
struct LineEvent {
    handle: u32,
    line: String,
}

#[derive(Clone, Serialize)]
struct ClosedEvent {
    handle: u32,
    error: Option<String>,
}

/// Moegliche Makropad-Ports: zuerst nach Produktname, dann Espressif-Kennung
#[tauri::command]
pub fn serial_ports() -> Vec<PortInfo> {
    let mut found: Vec<PortInfo> = serialport::available_ports()
        .unwrap_or_default()
        .into_iter()
        // macOS listet jedes Geraet doppelt (tty.* und cu.*); cu.* ist das richtige zum Oeffnen
        .filter(|p| !p.port_name.starts_with("/dev/tty."))
        .filter_map(|p| match p.port_type {
            serialport::SerialPortType::UsbPort(usb) => {
                let product = usb.product.unwrap_or_default();
                let named = product.to_lowercase().contains("makropad");
                (named || usb.vid == ESPRESSIF_VID).then(|| PortInfo { label: p.port_name.clone(), id: p.port_name, named })
            }
            _ => None,
        })
        .collect();
    found.sort_by_key(|p| !p.named);
    found
}

/// Port oeffnen. Zeilen kommen als Ereignis "serial-line", das Ende als "serial-closed".
/// handle vergibt die Oberflaeche (so kann sie die Ereignisse schon vor dem Oeffnen zuordnen).
#[tauri::command]
pub fn serial_open(app: AppHandle, serial: State<SerialState>, handle: u32, name: String) -> Result<(), String> {
    let mut port = serialport::new(&name, BAUD_RATE)
        .timeout(READ_TIMEOUT)
        .dtr_on_open(true)
        .open()
        .map_err(|e| format!("{name} ist belegt ({e}). Serieller Monitor offen?"))?;
    // DTR und RTS an, wie ein Terminal (DTR zuerst; eine bestimmte DTR/RTS-Folge startet den Bootloader)
    let _ = port.write_data_terminal_ready(true);
    let _ = port.write_request_to_send(true);

    let link = Arc::new(Link::default());
    serial.links.lock().unwrap().insert(handle, link.clone());
    let serial = serial.inner().clone();
    thread::spawn(move || {
        let error = run(&app, handle, &link, port);
        serial.links.lock().unwrap().remove(&handle);
        let _ = app.emit("serial-closed", ClosedEvent { handle, error });
    });
    Ok(())
}

/// Text senden (wird im Hintergrund geschrieben)
#[tauri::command]
pub fn serial_write(serial: State<SerialState>, handle: u32, text: String) -> Result<(), String> {
    let link = serial.links.lock().unwrap().get(&handle).cloned().ok_or("not_connected")?;
    link.outbox.lock().unwrap().extend(text.as_bytes());
    Ok(())
}

#[tauri::command]
pub fn serial_close(serial: State<SerialState>, handle: u32) {
    if let Some(link) = serial.links.lock().unwrap().get(&handle) {
        link.closing.store(true, Ordering::SeqCst);
    }
}

/// Lese-/Schreibschleife eines Ports. Rueckgabe: Fehlertext, None = regulaer geschlossen.
fn run(app: &AppHandle, handle: u32, link: &Link, mut port: Box<dyn serialport::SerialPort>) -> Option<String> {
    let mut buffer: Vec<u8> = Vec::with_capacity(16 * 1024);
    let mut chunk = [0u8; 4096];
    let error = loop {
        if link.closing.load(Ordering::SeqCst) {
            break None;
        }
        if let Err(e) = write_pending(link, &mut port) {
            break Some(e.to_string());
        }
        match port.read(&mut chunk) {
            Ok(0) => {}
            Ok(n) => {
                buffer.extend_from_slice(&chunk[..n]);
                while let Some(pos) = buffer.iter().position(|&b| b == b'\n') {
                    let line: Vec<u8> = buffer.drain(..=pos).collect();
                    let line = String::from_utf8_lossy(&line).trim().to_string();
                    if !line.is_empty() {
                        let _ = app.emit("serial-line", LineEvent { handle, line });
                    }
                }
            }
            Err(e) if e.kind() == ErrorKind::TimedOut => {}
            Err(e) => break Some(e.to_string()), // Geraet abgesteckt oder neu gestartet
        }
    };
    // DTR vor RTS abschalten: die umgekehrte Folge gehoert zur Bootloader-Sequenz
    let _ = port.write_data_terminal_ready(false);
    let _ = port.write_request_to_send(false);
    error
}

/// Ein Stueck aus der Warteschlange schreiben. Was der Port nicht angenommen hat, bleibt vorne stehen.
fn write_pending(link: &Link, port: &mut Box<dyn serialport::SerialPort>) -> std::io::Result<()> {
    let slice: Vec<u8> = {
        let mut outbox = link.outbox.lock().unwrap();
        let n = outbox.len().min(WRITE_SLICE);
        outbox.drain(..n).collect()
    };
    if slice.is_empty() {
        return Ok(());
    }
    port.set_timeout(WRITE_TIMEOUT)?;
    let result = port.write(&slice);
    port.set_timeout(READ_TIMEOUT)?;
    // Auch eine Zeitueberschreitung ist ein Fehler: die Oberflaeche verbindet neu
    let written = result?;
    if written < slice.len() {
        let mut outbox = link.outbox.lock().unwrap();
        for &b in slice[written..].iter().rev() {
            outbox.push_front(b);
        }
    }
    Ok(())
}
