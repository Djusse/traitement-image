import React, { useState } from 'react'

const WIDTH = 256
const HEIGHT = 100

const percent = new Intl.NumberFormat('fr-FR', { style: 'percent', maximumFractionDigits: 2 })
const decimal = new Intl.NumberFormat('fr-FR', { maximumFractionDigits: 1 })

const STATISTICS = [
  ['min', 'Min'], ['max', 'Max'], ['mean', 'Moyenne'],
  ['median', 'Médiane'], ['deviation', 'Écart-type'],
]

/** Histogrammes de luminance superposés (0–255) et tableau de statistiques. */
export default function LevelsChart({ series }) {
  const [level, setLevel] = useState(null)
  const { top, peak } = scale(series)

  const locate = (event) => {
    const box = event.currentTarget.getBoundingClientRect()
    const position = Math.floor(((event.clientX - box.left) / box.width) * WIDTH)
    setLevel(Math.min(Math.max(position, 0), WIDTH - 1))
  }
  const step = (event) => {
    const delta = { ArrowLeft: -1, ArrowRight: 1 }[event.key]
    if (!delta) return
    event.preventDefault()
    setLevel((current) => Math.min(Math.max((current ?? 127) + delta, 0), WIDTH - 1))
  }

  return (
    <figure className="levels">
      <figcaption className="spread">
        <span className="section-title">Histogramme des niveaux</span>
        <span className="row small">
          {series.map((item) => (
            <span className="levels-key" key={item.key}>
              <i className={`levels-swatch ${item.key}`} />{item.label}
            </span>
          ))}
        </span>
      </figcaption>

      <span className="levels-max">{percent.format(top)} des pixels
        {peak > top && `, échelle coupée (pic à ${percent.format(peak)})`}
      </span>
      <div
        className="levels-plot"
        onPointerMove={locate}
        onPointerLeave={() => setLevel(null)}
        onKeyDown={step}
        onBlur={() => setLevel(null)}
        tabIndex={0}
        role="img"
        aria-label="Histogrammes avant et après ; flèches gauche et droite pour lire un niveau"
      >
        <svg viewBox={`0 0 ${WIDTH} ${HEIGHT}`} preserveAspectRatio="none" aria-hidden="true">
          {series.map((item) => (
            <path key={item.key} className={item.key} d={outline(item.shares, top)} />
          ))}
        </svg>
        {level != null && (
          <>
            <span className="levels-cursor" style={{ left: `${((level + 0.5) / WIDTH) * 100}%` }} />
            <div className={`levels-tip${level > 128 ? ' flip' : ''}`}
              style={{ left: `${((level + 0.5) / WIDTH) * 100}%` }}
            >
              <span className="muted">niveau {level}</span>
              {series.map((item) => (
                <span key={item.key} className="levels-key">
                  <i className={`levels-swatch ${item.key}`} />
                  <strong>{percent.format(item.shares[level])}</strong> {item.label}
                </span>
              ))}
            </div>
          </>
        )}
      </div>
      <div className="levels-axis" aria-hidden="true">
        <span>0</span><span>64</span><span>128</span><span>192</span><span>255</span>
      </div>

      <div className="table-wrap">
        <table className="data-table">
          <thead>
            <tr>
              <th>Luminance</th>
              {STATISTICS.map(([key, label]) => <th className="num" key={key}>{label}</th>)}
            </tr>
          </thead>
          <tbody>
            {series.map((item) => (
              <tr key={item.key}>
                <td>{item.label}</td>
                {STATISTICS.map(([key]) => (
                  <td className="num" key={key}>{decimal.format(item[key])}</td>
                ))}
              </tr>
            ))}
          </tbody>
        </table>
      </div>
    </figure>
  )
}

/**
 * Haut de l'échelle. Un niveau ultra-majoritaire (fond noir d'une différence)
 * écraserait tout le reste : il est alors coupé, et l'affichage le signale.
 */
function scale(series) {
  const shares = series.flatMap((item) => item.shares).filter(Boolean).sort((a, b) => a - b)
  const peak = shares[shares.length - 1]
  const usual = shares[Math.floor(shares.length * 0.9)]
  return { peak, top: Math.min(peak, usual * 6) }
}

/** Contour en escalier : une marche par niveau. */
function outline(shares, top) {
  const y = (share) => HEIGHT - Math.min(share / top, 1) * (HEIGHT - 2) - 1
  return `M0 ${HEIGHT} ${shares.map((share, x) => `V${y(share).toFixed(2)} H${x + 1}`).join(' ')} V${HEIGHT}`
}
