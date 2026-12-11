(function (root, factory) {
  const api = factory();
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.CitadelMedia = api;
})(globalThis, function () {
  function createMediaController({ random = Math.random } = {}) {
    let queue = [],
      index = -1,
      shuffle = false,
      repeatMode = 'off';
    const copy = (x) => (x ? { ...x } : null);
    return {
      add(items) {
        for (const item of items) if (!queue.some((x) => x.id === item.id)) queue.push({ ...item });
        if (index < 0 && queue.length) index = 0;
        return this.snapshot();
      },
      clear() {
        queue = [];
        index = -1;
      },
      current() {
        return copy(queue[index]);
      },
      select(i) {
        if (i < 0 || i >= queue.length) return null;
        index = i;
        return copy(queue[index]);
      },
      next({ ended = false } = {}) {
        if (!queue.length) return null;
        if (ended && repeatMode === 'one') return copy(queue[index]);
        if (shuffle && queue.length > 1) {
          let n = index;
          while (n === index) n = Math.floor(random() * queue.length);
          index = n;
          return copy(queue[index]);
        }
        if (index + 1 < queue.length) {
          index++;
          return copy(queue[index]);
        }
        if (repeatMode === 'all') {
          index = 0;
          return copy(queue[index]);
        }
        return null;
      },
      previous() {
        if (!queue.length) return null;
        if (index > 0) {
          index--;
          return copy(queue[index]);
        }
        if (repeatMode === 'all') {
          index = queue.length - 1;
          return copy(queue[index]);
        }
        return null;
      },
      setShuffle(v) {
        shuffle = Boolean(v);
        return shuffle;
      },
      setRepeatMode(v) {
        if (!['off', 'one', 'all'].includes(v)) throw new Error('Invalid repeat mode');
        repeatMode = v;
        return repeatMode;
      },
      snapshot() {
        return { queue: queue.map(copy), index, shuffle, repeatMode, current: copy(queue[index]) };
      },
    };
  }
  return { createMediaController };
});
