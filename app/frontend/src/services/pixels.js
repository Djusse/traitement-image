/** Lecture et comparaison de pixels côté navigateur (à partir des aperçus PNG). */

const cache = new Map()

/** Charge une image et retourne `{ url, width, height, data }` (RGBA). */
export function loadPixels(url) {
  if (!cache.has(url)) {
    if (cache.size >= 12) cache.delete(cache.keys().next().value)
    const promise = decode(url)
    promise.catch(() => cache.delete(url))
    cache.set(url, promise)
  }
  return cache.get(url)
}

async function decode(url) {
  const image = new Image()
  image.src = url
  await image.decode()
  const canvas = document.createElement('canvas')
  canvas.width = image.naturalWidth
  canvas.height = image.naturalHeight
  const context = canvas.getContext('2d', { willReadFrequently: true })
  context.drawImage(image, 0, 0)
  const { data } = context.getImageData(0, 0, canvas.width, canvas.height)
  return { url, width: canvas.width, height: canvas.height, data }
}

export function sameSize(a, b) {
  return a.width === b.width && a.height === b.height
}

/** Luminance BT.601 arrondie, comme dans tout le projet (§4). */
function luminance(data, offset) {
  return Math.floor(
    0.299 * data[offset] + 0.587 * data[offset + 1] + 0.114 * data[offset + 2] + 0.5,
  )
}

/** Valeur lisible d'un pixel : `128` en gris, `12, 40, 200` en couleur. */
export function pixelText(pixels, x, y) {
  if (!pixels || x >= pixels.width || y >= pixels.height) return '—'
  const offset = (y * pixels.width + x) * 4
  const [r, g, b] = pixels.data.slice(offset, offset + 3)
  return r === g && g === b ? String(r) : `${r}, ${g}, ${b}`
}

/** Écarts entre deux images de même taille, sur les trois canaux. */
export function measureDifference(a, b) {
  let max = 0
  let sum = 0
  let squares = 0
  let changed = 0
  for (let i = 0; i < a.data.length; i += 4) {
    let pixelMax = 0
    for (let channel = 0; channel < 3; channel += 1) {
      const delta = Math.abs(a.data[i + channel] - b.data[i + channel])
      sum += delta
      squares += delta * delta
      if (delta > pixelMax) pixelMax = delta
    }
    if (pixelMax > 0) changed += 1
    if (pixelMax > max) max = pixelMax
  }
  const samples = (a.data.length / 4) * 3
  const mse = squares / samples
  return {
    max,
    mean: sum / samples,
    changed: changed / (a.data.length / 4),
    psnr: mse === 0 ? Infinity : 10 * Math.log10((255 * 255) / mse),
  }
}

/** Dessine |a − b| multiplié par `gain` dans un canvas. */
export function drawDifference(canvas, a, b, gain) {
  canvas.width = a.width
  canvas.height = a.height
  const context = canvas.getContext('2d')
  const image = context.createImageData(a.width, a.height)
  for (let i = 0; i < a.data.length; i += 4) {
    for (let channel = 0; channel < 3; channel += 1) {
      image.data[i + channel] = Math.abs(a.data[i + channel] - b.data[i + channel]) * gain
    }
    image.data[i + 3] = 255
  }
  context.putImageData(image, 0, 0)
}

/** Histogramme (part des pixels par niveau) et statistiques de luminance. */
export function measureLevels(pixels) {
  const counts = new Array(256).fill(0)
  for (let i = 0; i < pixels.data.length; i += 4) counts[luminance(pixels.data, i)] += 1
  const total = pixels.width * pixels.height

  let mean = 0
  let min = 255
  let max = 0
  counts.forEach((count, level) => {
    mean += count * level
    if (count > 0) { min = Math.min(min, level); max = level }
  })
  mean /= total
  const variance = counts.reduce((sum, n, level) => sum + n * (level - mean) ** 2, 0) / total
  let seen = 0
  const median = counts.findIndex((count) => { seen += count; return seen * 2 >= total })
  return {
    shares: counts.map((count) => count / total),
    min, max, mean, median, deviation: Math.sqrt(variance),
  }
}
