// Controls for music/video websites, shared by Silly Rabbit Music Player and the Lite edition.
// Both editions inject this file into the website page, then call window.__citadelSite.
// Keep it plain browser JavaScript with no dependencies.
(function () {
  if (window.__citadelSite) return;

  // Buttons the common music sites use for next/previous.
  const TRACK_BUTTONS = {
    next: [
      'ytmusic-player-bar .next-button',
      '.ytp-next-button',
      '[data-testid="control-button-skip-forward"]',
      '.skipControl__next',
      'button[aria-label^="Next" i]',
      'button[title^="Next" i]',
      'button[aria-label*="next track" i]',
    ],
    previous: [
      'ytmusic-player-bar .previous-button',
      '.ytp-prev-button',
      '[data-testid="control-button-skip-back"]',
      '.skipControl__previous',
      'button[aria-label^="Previous" i]',
      'button[title^="Previous" i]',
      'button[aria-label*="previous track" i]',
    ],
  };

  // The media element the site is actually using. Sites such as YouTube keep extra
  // hover-preview <video> elements around, so the first match is not enough.
  function media() {
    const all = [...document.querySelectorAll('video,audio')];
    return all.find((m) => !m.paused) || all.find((m) => m.currentSrc && m.duration) || all[0];
  }

  function visible(el) {
    return el && !el.disabled && el.getClientRects().length > 0;
  }

  window.__citadelSite = {
    media,
    play() {
      const m = media();
      if (!m) return false;
      m.muted = false;
      m.play().catch(() => {});
      return true;
    },
    pause() {
      const m = media();
      if (m) m.pause();
      return !!m;
    },
    seek(seconds) {
      const m = media();
      if (!m) return false;
      const end = Number.isFinite(m.duration) ? m.duration : Infinity;
      m.currentTime = Math.max(0, Math.min(end, m.currentTime + (Number(seconds) || 0)));
      return true;
    },
    volume(level) {
      const m = media();
      if (!m) return false;
      m.muted = false;
      m.volume = Math.max(0, Math.min(1, Number(level) || 0));
      return true;
    },
    // Presses the site's own next/previous button. Returns false when none was found.
    skip(direction) {
      for (const selector of TRACK_BUTTONS[direction] || []) {
        const button = document.querySelector(selector);
        if (visible(button)) {
          button.click();
          return true;
        }
      }
      return false;
    },
    loop(on) {
      const m = media();
      if (m) m.loop = !!on;
      return !!m;
    },
    nowPlaying() {
      const m = media();
      const md = navigator.mediaSession && navigator.mediaSession.metadata;
      return {
        title: (md && md.title) || document.title || 'Music website',
        artist: (md && md.artist) || location.hostname,
        playing: m ? !m.paused : false,
      };
    },
    // Sends every media element on the page to the output device with this name
    // ('' = system default). Device ids differ per site, so devices are matched by name.
    async output(label) {
      let id = '';
      if (label) {
        const devices = await navigator.mediaDevices.enumerateDevices();
        const device = devices.find((d) => d.kind === 'audiooutput' && d.label === label);
        if (!device) return false;
        id = device.deviceId;
      }
      for (const m of document.querySelectorAll('video,audio'))
        if (m.setSinkId && m.sinkId !== id) await m.setSinkId(id).catch(() => {});
      return true;
    },
  };
})();
