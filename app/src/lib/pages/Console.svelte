<script lang="ts">
  import { tick } from "svelte";
  import { device } from "$lib/device.svelte";

  let list: HTMLDivElement | undefined = $state();
  let follow = $state(true);

  // Bei neuen Zeilen ans Ende scrollen, solange der Nutzer nicht hochgescrollt hat
  $effect(() => {
    void device.logs.length;
    if (follow) tick().then(() => list?.scrollTo({ top: list.scrollHeight }));
  });

  function onScroll() {
    if (!list) return;
    follow = list.scrollHeight - list.scrollTop - list.clientHeight < 40;
  }

  const paused = $derived(device.status.state === "paused");
</script>

<div class="page console-page">
  <div class="page-header">
    <div>
      <h1>Konsole</h1>
      <p>Protokollausgaben des Makropads. Zum Flashen oder für den seriellen Monitor die Verbindung trennen.</p>
    </div>
    <div class="actions">
      <button class="btn" onclick={() => device.clearLogs()}>Leeren</button>
      <button class="btn" class:primary={paused} onclick={() => device.setPaused(!paused)}>
        {paused ? "Wieder verbinden" : "Verbindung trennen"}
      </button>
    </div>
  </div>

  <div class="log card" bind:this={list} onscroll={onScroll}>
    {#each device.logs as line (line.id)}
      <div class="line"><span class="time">{line.time}</span><span class="text">{line.text}</span></div>
    {:else}
      <div class="empty">Noch keine Ausgaben. Tipp: Systeminfos erscheinen nach dem Verbinden.</div>
    {/each}
  </div>
</div>

<style>
  .console-page {
    display: flex;
    flex-direction: column;
  }
  .actions {
    display: flex;
    gap: 10px;
  }
  .log {
    flex: 1;
    min-height: 0;
    overflow-y: auto;
    padding: 14px 16px;
    font-family: var(--mono);
    font-size: 12.5px;
    line-height: 1.6;
    background: #0b0d11;
    user-select: text;
  }
  .line {
    display: flex;
    gap: 14px;
    white-space: pre-wrap;
    word-break: break-word;
  }
  .time {
    color: var(--faint);
    flex: none;
  }
  .empty {
    color: var(--faint);
    font-family: var(--font);
  }
</style>
