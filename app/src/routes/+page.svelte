<script lang="ts">
  import { onMount } from "svelte";
  import Icon from "$lib/components/Icon.svelte";
  import { device } from "$lib/device.svelte";
  import { toasts } from "$lib/toast.svelte";
  import Console from "$lib/pages/Console.svelte";
  import Gifs from "$lib/pages/Gifs.svelte";
  import Macros from "$lib/pages/Macros.svelte";
  import Overview from "$lib/pages/Overview.svelte";
  import Scenes from "$lib/pages/Scenes.svelte";
  import Settings from "$lib/pages/Settings.svelte";

  type PageId = "overview" | "macros" | "scenes" | "gifs" | "settings" | "console";

  const NAV: { id: PageId; label: string; icon: string; soon?: boolean }[] = [
    { id: "overview", label: "Übersicht", icon: "home" },
    { id: "macros", label: "Makros", icon: "keyboard" },
    { id: "scenes", label: "Tiere & Hintergründe", icon: "eye_open" },
    { id: "gifs", label: "GIFs", icon: "image" },
    { id: "settings", label: "Einstellungen", icon: "settings" },
    { id: "console", label: "Konsole", icon: "list" },
  ];

  let page = $state<PageId>("overview");

  const STATE_TEXT = {
    unsupported: "Browser ohne USB",
    searching: "Suche Makropad …",
    connecting: "Verbinde …",
    connected: "Verbunden",
    paused: "Getrennt",
  } as const;

  onMount(() => {
    device.init().catch((e) => toasts.error(String(e)));
  });
</script>

<div class="shell">
  <nav class="sidebar">
    <div class="brand">
      <div class="logo"><span></span></div>
      <span class="brand-name">Makropad</span>
    </div>

    <div class="nav">
      {#each NAV as item (item.id)}
        <button
          class="nav-item"
          class:active={page === item.id}
          disabled={item.soon}
          onclick={() => (page = item.id)}
        >
          <span class="nav-icon"><Icon name={item.icon} size={17} /></span>
          {item.label}
          {#if item.soon}<span class="soon">bald</span>{/if}
        </button>
      {/each}
    </div>

    <div class="status" data-state={device.status.state}>
      <span class="dot"></span>
      <div class="status-text">
        <span>{STATE_TEXT[device.status.state]}</span>
        {#if device.connected && device.status.info}
          <span class="hint">Firmware {device.status.info.firmware}</span>
        {:else if device.status.error}
          <span class="hint" title={device.status.error}>Anschluss belegt</span>
        {:else if device.status.state === "searching" && device.canChoosePort}
          <button class="link" onclick={() => device.choosePort()}>Makropad auswählen</button>
        {/if}
      </div>
    </div>
  </nav>

  <main class="content">
    {#if page === "overview"}
      <Overview navigate={(p) => (page = p as PageId)} />
    {:else if page === "macros"}
      <Macros />
    {:else if page === "scenes"}
      <Scenes />
    {:else if page === "gifs"}
      <Gifs />
    {:else if page === "settings"}
      <Settings />
    {:else if page === "console"}
      <Console />
    {/if}
  </main>

  <div class="toasts">
    {#each toasts.items as t (t.id)}
      <button class="toast {t.kind}" onclick={() => toasts.dismiss(t.id)}>{t.text}</button>
    {/each}
  </div>
</div>

<style>
  .shell {
    display: grid;
    grid-template-columns: 232px 1fr;
    height: 100vh;
  }
  .sidebar {
    display: flex;
    flex-direction: column;
    padding: 22px 14px 16px;
    background: #12141a;
    border-right: 1px solid var(--border);
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 0 10px 26px;
  }
  .logo {
    width: 34px;
    height: 34px;
    border-radius: 50%;
    background: conic-gradient(from 200deg, #00c2d1, #8e4ec6, #f76b15, #2ebd59, #00c2d1);
    display: grid;
    place-items: center;
  }
  .logo span {
    width: 22px;
    height: 22px;
    border-radius: 50%;
    background: #12141a;
  }
  .brand-name {
    font-family: var(--font-display);
    font-size: 18px;
    font-weight: 500;
  }
  .nav {
    display: flex;
    flex-direction: column;
    gap: 3px;
    flex: 1;
  }
  .nav-item {
    display: flex;
    align-items: center;
    gap: 12px;
    height: 40px;
    padding: 0 12px;
    border: none;
    border-radius: var(--radius-sm);
    background: transparent;
    color: var(--muted);
    cursor: pointer;
    text-align: left;
    font-weight: 500;
    transition: background 0.15s, color 0.15s;
  }
  .nav-item:hover:not(:disabled) {
    background: var(--panel);
    color: var(--text);
  }
  .nav-item.active {
    background: var(--panel-2);
    color: var(--text);
  }
  .nav-item.active .nav-icon {
    color: #8fa6ff;
  }
  .nav-item:disabled {
    opacity: 0.45;
    cursor: default;
  }
  .nav-icon {
    width: 22px;
    display: grid;
    place-items: center;
  }
  .soon {
    margin-left: auto;
    font-size: 11px;
    padding: 1px 7px;
    border-radius: 10px;
    background: var(--panel-3);
  }
  .status {
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 12px;
    border-radius: var(--radius-sm);
    background: var(--panel);
    border: 1px solid var(--border);
  }
  .status-text {
    display: flex;
    flex-direction: column;
    font-size: 13px;
    font-weight: 500;
    min-width: 0;
  }
  .dot {
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: var(--orange);
    flex: none;
    animation: pulse 1.4s ease-in-out infinite;
  }
  .status[data-state="connected"] .dot {
    background: var(--green);
    box-shadow: 0 0 10px var(--green);
    animation: none;
  }
  .status[data-state="paused"] .dot,
  .status[data-state="unsupported"] .dot {
    background: var(--faint);
    animation: none;
  }
  .link {
    padding: 0;
    border: none;
    background: none;
    color: var(--accent);
    font: inherit;
    font-size: 12px;
    text-align: left;
    cursor: pointer;
  }
  .link:hover {
    text-decoration: underline;
  }
  .content {
    min-width: 0;
    height: 100vh;
    overflow: hidden;
  }
  .toasts {
    position: fixed;
    right: 22px;
    bottom: 22px;
    display: flex;
    flex-direction: column;
    gap: 8px;
    z-index: 10;
  }
  .toast {
    max-width: 380px;
    padding: 12px 16px;
    border-radius: var(--radius-sm);
    border: 1px solid var(--border-strong);
    background: var(--panel-2);
    box-shadow: var(--shadow);
    text-align: left;
    cursor: pointer;
    animation: slide-in 0.2s ease-out;
  }
  .toast.success {
    border-color: rgba(46, 189, 89, 0.5);
  }
  .toast.error {
    border-color: rgba(229, 72, 77, 0.6);
    background: #2a1517;
  }
  @keyframes pulse {
    50% {
      opacity: 0.35;
    }
  }
  @keyframes slide-in {
    from {
      transform: translateY(8px);
      opacity: 0;
    }
  }
</style>
