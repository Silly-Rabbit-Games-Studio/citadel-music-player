(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.CitadelVisualizer = api;
})(globalThis, function () {
  function frequencyBars(data, count) {
    if (!count) return [];
    const out = [];
    for (let bar = 0; bar < count; bar++) {
      const start = Math.floor(Math.pow(bar / count, 1.7) * data.length),
        end = Math.max(start + 1, Math.floor(Math.pow((bar + 1) / count, 1.7) * data.length));
      let sum = 0,
        n = 0;
      for (let i = start; i < Math.min(end, data.length); i++) {
        sum += data[i] * data[i];
        n++;
      }
      out.push(n ? Math.min(1, Math.sqrt(sum / n) / 255) : 0);
    }
    return out;
  }
  function createSpectrum({
    audioElement,
    barElements,
    requestFrame = requestAnimationFrame,
    cancelFrame = cancelAnimationFrame,
  }) {
    let enabled = true,
      sinkId = '',
      frame,
      context,
      analyser,
      data;
    function idle() {
      barElements.forEach((b) => (b.style.height = '4px'));
    }
    function tick() {
      if (!enabled || audioElement.paused) {
        idle();
        return;
      }
      analyser.getByteFrequencyData(data);
      frequencyBars(data, barElements.length).forEach(
        (v, i) => (barElements[i].style.height = `${4 + v * 34}px`),
      );
      frame = requestFrame(tick);
    }
    function start() {
      if (!enabled) return;
      try {
        if (!context) {
          const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
          context = new AC();
          if (sinkId && context.setSinkId) context.setSinkId(sinkId).catch(() => {});
          const source = context.createMediaElementSource(audioElement);
          analyser = context.createAnalyser();
          analyser.fftSize = 256;
          analyser.smoothingTimeConstant = 0.72;
          source.connect(analyser);
          analyser.connect(context.destination);
          data = new Uint8Array(analyser.frequencyBinCount);
        }
        context.resume();
        cancelFrame(frame);
        tick();
      } catch {
        barElements.forEach(
          (b, i) => (b.style.height = audioElement.paused ? '4px' : `${8 + (i % 4) * 7}px`),
        );
      }
    }
    function stop() {
      cancelFrame(frame);
      idle();
    }
    return {
      start,
      stop,
      setEnabled(v) {
        enabled = Boolean(v);
        if (!enabled) stop();
        return enabled;
      },
      // Audio wired into Web Audio plays through the AudioContext, so the chosen output
      // device has to be set here as well as on the media element.
      setSinkId(id) {
        sinkId = id || '';
        if (context?.setSinkId) return context.setSinkId(sinkId).catch(() => {});
      },
      destroy() {
        stop();
        analyser?.disconnect();
        context?.close();
      },
    };
  }
  return { frequencyBars, createSpectrum };
});
