// Port-Schicht: das Einzige, was sich zwischen Web-App (Web Serial) und Desktop-App (Tauri) unterscheidet.
// Darueber liegt das gemeinsame Protokoll (device.svelte.ts).

/** Ein moeglicher Makropad-Port */
export interface PortInfo {
  id: string;
  label: string;
}

export interface LinkHandlers {
  /** Eine empfangene Zeile (ohne Zeilenende) */
  onLine(line: string): void;
  /** Port wurde geschlossen; error = Grund, undefined = von uns geschlossen */
  onClose(error?: string): void;
}

/** Ein geoeffneter Port */
export interface SerialLink {
  /** Text senden; reiht sich hinter vorherige Sendungen ein */
  write(text: string): Promise<void>;
  close(): Promise<void>;
}

export interface SerialBackend {
  kind: "web" | "tauri";
  /** Ports, die ohne Rueckfrage geoeffnet werden duerfen (im Browser: bereits freigegebene) */
  ports(): Promise<PortInfo[]>;
  /** Nur im Browser: Auswahldialog fuer einen neuen Port (muss durch einen Klick ausgeloest werden) */
  choosePort?(): Promise<PortInfo | null>;
  /** Wirft einen Fehlertext, wenn der Port belegt ist */
  open(port: PortInfo, handlers: LinkHandlers): Promise<SerialLink>;
}

export const ESPRESSIF_VID = 0x303a;
export const BAUD_RATE = 115200;
