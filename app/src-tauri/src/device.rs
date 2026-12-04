//! Verbindung zum Makropad ueber USB-Seriell.
//!
//! Protokoll: eine JSON-Nachricht pro Zeile. Anfragen tragen eine "id", die Antwort dieselbe.
//! Zeilen, die nicht mit '{' beginnen, sind Protokollausgaben des Geraets (Konsole).
//!
//! Ein Hintergrund-Thread sucht das Geraet, verbindet sich, liest alle Zeilen, schickt alle 2 s
//! ein "ping" (sonst gibt das Geraet nach 5 s das USB-Laufwerk wieder frei) und verbindet nach
//! einer Unterbrechung (z. B. Flashen) automatisch neu.

use serde::Serialize;
use serde_json::{json, Map, Value};
use std::collections::HashMap;
use std::io::{ErrorKind, Read, Write};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::mpsc;
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter};

const ESPRESSIF_VID: u16 = 0x303A;
const BAUD_RATE: u32 = 115_200;
const READ_TIMEOUT: Duration = Duration::from_millis(50);
const SCAN_INTERVAL: Duration = Duration::from_millis(1500);
const HANDSHAKE_TIMEOUT: Duration = Duration::from_secs(3);
const PING_INTERVAL: Duration = Duration::from_secs(2);
/// Ports, die nicht geantwortet haben, so lange nicht erneut versuchen
const RETRY_BAD_PORT_AFTER: Duration = Duration::from_secs(10);
pub const REQUEST_TIMEOUT: Duration = Duration::from_secs(5);
/// Kennung der Verbindungsanfrage ("info" direkt nach dem Oeffnen)
const HANDSHAKE_ID: u64 = 0;

#[derive(Clone, Serialize, PartialEq)]
#[serde(rename_all = "lowercase")]
pub enum State {
    /// kein Geraet gefunden
    Searching,
    /// Port geoeffnet, warte auf Antwort
    Connecting,
    Connected,
    /// vom Nutzer getrennt (Port freigegeben, z. B. fuer den seriellen Monitor)
    Paused,
}

#[derive(Clone, Serialize)]
pub struct Status {
    pub state: State,
    pub port: Option<String>,
    /// Antwort auf "info" (Firmware, Speicher ...)
    pub info: Option<Value>,
    /// Hinweis fuer die Anzeige, z. B. "Port belegt"
    pub error: Option<String>,
}

pub struct Device {
    app: AppHandle,
    writer: Mutex<Option<Box<dyn serialport::SerialPort>>>,
    pending: Mutex<HashMap<u64, mpsc::Sender<Value>>>,
    next_id: AtomicU64,
    status: Mutex<Status>,
    paused: AtomicBool,
}

impl Device {
    pub fn start(app: AppHandle) -> Arc<Device> {
        let device = Arc::new(Device {
            app,
            writer: Mutex::new(None),
            pending: Mutex::new(HashMap::new()),
            next_id: AtomicU64::new(1),
            status: Mutex::new(Status { state: State::Searching, port: None, info: None, error: None }),
            paused: AtomicBool::new(false),
        });
        let worker = device.clone();
        thread::spawn(move || worker.run());
        device
    }

    pub fn status(&self) -> Status {
        self.status.lock().unwrap().clone()
    }

    pub fn set_paused(&self, paused: bool) {
        self.paused.store(paused, Ordering::SeqCst);
    }

    /// Anfrage senden und auf die Antwort warten. Fehler: Fehlercode des Geraets oder
    /// "not_connected" / "timeout" / "write_failed".
    pub fn request(&self, cmd: &str, params: Value, timeout: Duration) -> Result<Value, String> {
        let rx = self.send(cmd, params)?;
        self.wait(rx, timeout)
    }

    /// Anfrage senden, ohne zu warten (fuer ueberlappende Upload-Bloecke)
    pub fn send(&self, cmd: &str, params: Value) -> Result<(u64, mpsc::Receiver<Value>), String> {
        if self.status.lock().unwrap().state != State::Connected {
            return Err("not_connected".into());
        }
        let id = self.next_id.fetch_add(1, Ordering::SeqCst);
        let mut msg = match params {
            Value::Object(map) => map,
            _ => Map::new(),
        };
        msg.insert("id".into(), json!(id));
        msg.insert("cmd".into(), json!(cmd));

        let (tx, rx) = mpsc::channel();
        self.pending.lock().unwrap().insert(id, tx);
        if self.write_line(&Value::Object(msg)).is_err() {
            self.pending.lock().unwrap().remove(&id);
            return Err("write_failed".into());
        }
        Ok((id, rx))
    }

    pub fn wait(&self, (id, rx): (u64, mpsc::Receiver<Value>), timeout: Duration) -> Result<Value, String> {
        match rx.recv_timeout(timeout) {
            Ok(res) => {
                if res.get("ok").and_then(Value::as_bool) == Some(true) {
                    Ok(res)
                } else {
                    Err(res.get("error").and_then(Value::as_str).unwrap_or("unknown").to_string())
                }
            }
            Err(mpsc::RecvTimeoutError::Timeout) => {
                self.pending.lock().unwrap().remove(&id);
                Err("timeout".into())
            }
            // Verbindung getrennt: alle offenen Anfragen werden verworfen
            Err(mpsc::RecvTimeoutError::Disconnected) => Err("not_connected".into()),
        }
    }

    fn write_line(&self, msg: &Value) -> std::io::Result<()> {
        let mut line = msg.to_string();
        line.push('\n');
        let mut guard = self.writer.lock().unwrap();
        match guard.as_mut() {
            Some(port) => {
                port.write_all(line.as_bytes())?;
                port.flush()
            }
            None => Err(std::io::Error::new(ErrorKind::NotConnected, "kein Port")),
        }
    }

    fn set_status(&self, state: State, port: Option<String>, info: Option<Value>, error: Option<String>) {
        let status = Status { state, port, info, error };
        *self.status.lock().unwrap() = status.clone();
        let _ = self.app.emit("device-status", status);
    }

    // ---------------------------------------------------------------- Hintergrund-Thread

    fn run(&self) {
        let mut bad_ports: HashMap<String, Instant> = HashMap::new();
        loop {
            if self.paused.load(Ordering::SeqCst) {
                if self.status().state != State::Paused {
                    self.set_status(State::Paused, None, None, None);
                }
                thread::sleep(Duration::from_millis(300));
                continue;
            }

            bad_ports.retain(|_, since| since.elapsed() < RETRY_BAD_PORT_AFTER);
            let Some(name) = find_port(&bad_ports) else {
                let current = self.status();
                if current.state != State::Searching || current.error.is_some() {
                    self.set_status(State::Searching, None, None, None);
                }
                thread::sleep(SCAN_INTERVAL);
                continue;
            };

            match self.session(&name) {
                SessionEnd::NoAnswer => {
                    bad_ports.insert(name, Instant::now());
                }
                SessionEnd::Busy(error) => {
                    // z. B. serieller Monitor offen: Hinweis anzeigen und spaeter erneut versuchen
                    self.set_status(State::Searching, Some(name), None, Some(error));
                    thread::sleep(SCAN_INTERVAL);
                }
                SessionEnd::Lost | SessionEnd::Paused => {}
            }
        }
    }

    /// Eine Verbindung vom Oeffnen bis zum Ende
    fn session(&self, name: &str) -> SessionEnd {
        let mut port = match serialport::new(name, BAUD_RATE).timeout(READ_TIMEOUT).dtr_on_open(true).open() {
            Ok(p) => p,
            Err(e) => return SessionEnd::Busy(format!("{name} ist belegt ({e}). Serieller Monitor offen?")),
        };
        // DTR und RTS an, wie ein Terminal. (Eine bestimmte DTR/RTS-Folge startet den Bootloader,
        // das einfache Einschalten nicht.)
        let _ = port.write_data_terminal_ready(true);
        let _ = port.write_request_to_send(true);
        let writer = match port.try_clone() {
            Ok(w) => w,
            Err(e) => return SessionEnd::Busy(format!("{name}: {e}")),
        };
        *self.writer.lock().unwrap() = Some(writer);
        self.set_status(State::Connecting, Some(name.to_string()), None, None);
        let _ = self.write_line(&json!({"id": HANDSHAKE_ID, "cmd": "info"}));

        let opened = Instant::now();
        let mut last_ping = Instant::now();
        let mut connected = false;
        let mut buffer: Vec<u8> = Vec::with_capacity(16 * 1024);
        let mut chunk = [0u8; 4096];

        let end = loop {
            if self.paused.load(Ordering::SeqCst) {
                break SessionEnd::Paused;
            }
            match port.read(&mut chunk) {
                Ok(0) => {}
                Ok(n) => {
                    buffer.extend_from_slice(&chunk[..n]);
                    while let Some(pos) = buffer.iter().position(|&b| b == b'\n') {
                        let line: Vec<u8> = buffer.drain(..=pos).collect();
                        let text = String::from_utf8_lossy(&line).trim().to_string();
                        if let Some(info) = self.handle_line(&text, connected) {
                            connected = true;
                            self.set_status(State::Connected, Some(name.to_string()), Some(info), None);
                        }
                    }
                }
                Err(e) if e.kind() == ErrorKind::TimedOut => {}
                Err(_) => break SessionEnd::Lost, // Geraet abgesteckt oder neu gestartet
            }

            if !connected && opened.elapsed() > HANDSHAKE_TIMEOUT {
                break SessionEnd::NoAnswer;
            }
            if connected && last_ping.elapsed() >= PING_INTERVAL {
                last_ping = Instant::now();
                let id = self.next_id.fetch_add(1, Ordering::SeqCst);
                if self.write_line(&json!({"id": id, "cmd": "ping"})).is_err() {
                    break SessionEnd::Lost;
                }
            }
        };

        // Aufraeumen: Port freigeben, offene Anfragen verwerfen (Sender fallen weg -> "not_connected")
        *self.writer.lock().unwrap() = None;
        self.pending.lock().unwrap().clear();
        if connected {
            let _ = self.app.emit("device-log", "— Verbindung getrennt —".to_string());
        }
        self.set_status(State::Searching, None, None, None);
        end
    }

    /// Eine empfangene Zeile verarbeiten. Liefert die Geraeteinfo, wenn damit die Verbindung steht.
    fn handle_line(&self, text: &str, connected: bool) -> Option<Value> {
        if text.is_empty() {
            return None;
        }
        if !text.starts_with('{') {
            let _ = self.app.emit("device-log", text.to_string());
            return None;
        }
        let Ok(msg) = serde_json::from_str::<Value>(text) else {
            let _ = self.app.emit("device-log", text.to_string());
            return None;
        };
        let id = msg.get("id").and_then(Value::as_u64);
        if !connected && id == Some(HANDSHAKE_ID) && msg.get("ok").and_then(Value::as_bool) == Some(true) {
            return Some(msg);
        }
        if let Some(id) = id {
            if let Some(tx) = self.pending.lock().unwrap().remove(&id) {
                let _ = tx.send(msg);
            }
        }
        None
    }
}

enum SessionEnd {
    /// Port offen, aber keine gueltige Antwort (anderes Geraet)
    NoAnswer,
    /// Port liess sich nicht oeffnen
    Busy(String),
    /// Verbindung abgebrochen
    Lost,
    Paused,
}

/// Makropad unter den seriellen Ports suchen: zuerst nach Produktname, sonst Espressif-VID
fn find_port(skip: &HashMap<String, Instant>) -> Option<String> {
    let ports = serialport::available_ports().ok()?;
    let mut by_vid = None;
    for p in ports {
        if skip.contains_key(&p.port_name) {
            continue;
        }
        // macOS listet jedes Geraet doppelt (tty.* und cu.*); cu.* ist das richtige zum Oeffnen
        if p.port_name.starts_with("/dev/tty.") {
            continue;
        }
        if let serialport::SerialPortType::UsbPort(usb) = &p.port_type {
            let product = usb.product.clone().unwrap_or_default().to_lowercase();
            if product.contains("makropad") {
                return Some(p.port_name);
            }
            if usb.vid == ESPRESSIF_VID && by_vid.is_none() {
                by_vid = Some(p.port_name);
            }
        }
    }
    by_vid
}
