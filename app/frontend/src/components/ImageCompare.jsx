import React, { useEffect, useMemo, useRef, useState } from 'react'
import {
  drawDifference, loadPixels, measureDifference, measureLevels, pixelText, sameSize,
} from '../services/pixels'
import LevelsChart from './LevelsChart'
import { Metric } from './ui.jsx'

const MODES = [
  { id: 'slider', label: 'Curseur' },
  { id: 'side', label: 'Côte à côte' },
  { id: 'difference', label: 'Différence' },
]

const percent = new Intl.NumberFormat('fr-FR', { style: 'percent', maximumFractionDigits: 1 })
const decimal = new Intl.NumberFormat('fr-FR', { maximumFractionDigits: 1 })

/**
 * Comparaison de deux images : curseur, côte à côte ou carte des différences,
 * avec lecture des pixels au survol, écarts chiffrés et histogrammes.
 */
export default function ImageCompare({ before, after, beforeLabel = 'Entrée', afterLabel = 'Sortie' }) {
  const [pixels, setPixels] = useState(null)
  const [failed, setFailed] = useState(false)
  const [mode, setMode] = useState('slider')
  const [position, setPosition] = useState(50)
  const [point, setPoint] = useState(null)

  useEffect(() => {
    let alive = true
    setPixels(null)
    setFailed(false)
    setPoint(null)
    Promise.all([loadPixels(before), loadPixels(after)])
      .then(([a, b]) => { if (alive) setPixels({ a, b }) })
      .catch(() => { if (alive) setFailed(true) })
    return () => { alive = false }
  }, [before, after])

  const comparable = pixels ? sameSize(pixels.a, pixels.b) : false
  const difference = useMemo(
    () => (comparable ? measureDifference(pixels.a, pixels.b) : null),
    [pixels, comparable],
  )
  const levels = useMemo(
    () => (pixels ? { before: measureLevels(pixels.a), after: measureLevels(pixels.b) } : null),
    [pixels],
  )

  if (failed) return <p className="small text-err">Aperçu impossible à charger.</p>
  if (!pixels) return <div className="lab-placeholder" aria-busy="true" />

  // Deux tailles différentes : superposer les images n'aurait pas de sens.
  const activeMode = comparable ? mode : 'side'

  const track = (event) => {
    const box = event.currentTarget.getBoundingClientRect()
    setPoint({
      u: Math.min(Math.max((event.clientX - box.left) / box.width, 0), 0.99999),
      v: Math.min(Math.max((event.clientY - box.top) / box.height, 0), 0.99999),
    })
  }
  const hover = { onPointerMove: track, onPointerLeave: () => setPoint(null) }

  return (
    <div className="stack">
      <div className="spread">
        <div className="segmented" role="group" aria-label="Mode de comparaison">
          {MODES.map((item) => (
            <button
              key={item.id}
              className={activeMode === item.id ? 'active' : ''}
              aria-pressed={activeMode === item.id}
              onClick={() => setMode(item.id)}
              disabled={!comparable && item.id !== 'side'}
              title={!comparable && item.id !== 'side' ? 'Les deux images n\'ont pas la même taille' : ''}
            >
              {item.label}
            </button>
          ))}
        </div>
        <PixelReadout point={point} pixels={pixels} />
      </div>

      {activeMode === 'slider' && (
        <div className="lab-stage">
          <Frame pixels={pixels.a} {...hover}>
            <Picture pixels={pixels.a} alt={beforeLabel} />
            <Picture
              pixels={pixels.b}
              alt={afterLabel}
              style={{ clipPath: `inset(0 0 0 ${position}%)` }}
            />
            <span className="lab-divider" style={{ left: `${position}%` }} />
            <input
              className="compare-range"
              type="range"
              min="0"
              max="100"
              value={position}
              onChange={(event) => setPosition(Number(event.target.value))}
              aria-label="Position du curseur avant/après"
            />
            <span className="compare-tag left">{beforeLabel}</span>
            <span className="compare-tag right">{afterLabel}</span>
          </Frame>
        </div>
      )}

      {activeMode === 'side' && (
        <div className="lab-pair">
          {[[pixels.a, beforeLabel], [pixels.b, afterLabel]].map(([item, label]) => (
            <figure key={label}>
              <Frame pixels={item} {...hover}>
                <Picture pixels={item} alt={label} />
                {point && <Crosshair point={point} />}
              </Frame>
              <figcaption>{label}, {item.width}×{item.height}</figcaption>
            </figure>
          ))}
        </div>
      )}

      {activeMode === 'difference' && (
        <DifferenceMap pixels={pixels} max={difference.max} hover={hover} />
      )}

      {difference && (
        <div className="metrics">
          <Metric value={percent.format(difference.changed)} label="pixels modifiés" />
          <Metric value={difference.max} label="écart maximal" />
          <Metric value={decimal.format(difference.mean)} label="écart moyen" />
          <Metric
            value={difference.psnr === Infinity ? 'identiques' : `${decimal.format(difference.psnr)} dB`}
            label="PSNR"
          />
        </div>
      )}

      <LevelsChart
        series={[
          { key: 'before', label: beforeLabel, ...levels.before },
          { key: 'after', label: afterLabel, ...levels.after },
        ]}
      />
    </div>
  )
}

/** Cadre au format exact de l'image : un pourcentage y désigne un pixel. */
function Frame({ pixels, children, ...events }) {
  const ratio = pixels.width / pixels.height
  return (
    <div
      className="lab-frame"
      style={{ aspectRatio: ratio, width: `min(100%, ${Math.round(460 * ratio)}px)` }}
      {...events}
    >
      {children}
    </div>
  )
}

function Picture({ pixels, alt, style }) {
  // Les petites images de test sont agrandies sans lissage : on voit les pixels.
  const small = Math.max(pixels.width, pixels.height) <= 256
  return (
    <img
      src={pixels.url}
      alt={alt}
      draggable="false"
      style={{ ...style, imageRendering: small ? 'pixelated' : undefined }}
    />
  )
}

function Crosshair({ point }) {
  return (
    <span className="lab-crosshair" style={{ left: `${point.u * 100}%`, top: `${point.v * 100}%` }} />
  )
}

function DifferenceMap({ pixels, max, hover }) {
  const canvasRef = useRef(null)
  const gain = max > 0 ? 255 / max : 1
  useEffect(() => {
    drawDifference(canvasRef.current, pixels.a, pixels.b, gain)
  }, [pixels, gain])
  return (
    <div className="lab-stage">
      <Frame pixels={pixels.a} {...hover}>
        <canvas ref={canvasRef} aria-label="Carte des différences" />
      </Frame>
      <p className="small muted">
        {max === 0
          ? 'Les deux images sont identiques.'
          : `Noir : aucun changement. Clair : fort écart (contraste ×${decimal.format(gain)}).`}
      </p>
    </div>
  )
}

function PixelReadout({ point, pixels }) {
  if (!point) return <span className="small muted">Survolez l'image pour lire un pixel</span>
  const read = (image) => pixelText(
    image, Math.floor(point.u * image.width), Math.floor(point.v * image.height),
  )
  return (
    <span className="small mono">
      ({Math.floor(point.u * pixels.a.width)}, {Math.floor(point.v * pixels.a.height)}){' '}
      <span className="muted">avant</span> {read(pixels.a)}{' '}
      <span className="muted">après</span> {read(pixels.b)}
    </span>
  )
}
