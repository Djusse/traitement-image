import React, { useMemo, useState } from 'react'
import { api } from '../services/api'
import { formatParams } from '../services/params'
import {
  Badge,
  Card,
  Empty,
  JsonView,
  Metric,
  formatBytes,
  formatScalar,
  formatTime,
} from './ui.jsx'

/**
 * Étape 4 — résultat d'exécution.
 * Slider avant/après, grille des sorties, JSON parsés et histogramme.
 */
export default function ResultViewer({ result, onUseAsInput }) {
  const outputs = result?.outputs || []
  const imageOutputs = outputs.filter((output) => output.preview_url)
  const jsonOutputs = outputs.filter((output) => output.type === 'json' && output.json != null)
  const otherOutputs = outputs.filter(
    (output) => !output.preview_url && output.type !== 'json',
  )

  const histogram = useMemo(() => {
    for (const output of jsonOutputs) {
      const values = findHistogram(output.json)
      if (values) return { filename: output.filename, values }
    }
    return null
  }, [jsonOutputs])

  if (!result) {
    return (
      <Card title="Résultat" step={4}>
        <Empty
          icon="🧪"
          title="Aucune exécution"
          hint="Choisissez un algorithme, ajustez ses paramètres puis cliquez sur « Exécuter »."
        />
      </Card>
    )
  }

  const params = result.algorithm?.params || {}
  const firstImage = imageOutputs[0]

  return (
    <Card
      title="Résultat"
      step={4}
      actions={(
        <>
          <Badge kind="ok">succès</Badge>
          <a
            className="btn btn-ghost btn-sm"
            href={api.resultZipUrl(result.execution_id)}
            title="Toutes les sorties dans une archive ZIP"
          >
            ⬇ ZIP
          </a>
        </>
      )}
    >
      <div className="stack">
        <div className="metrics">
          <Metric value={result.algorithm?.label || '—'} label="algorithme" />
          <Metric value={formatTime(result.execution_time_ms)} label="durée" />
          <Metric value={outputs.length} label="sorties" />
          <Metric
            value={`${result.input?.width || '?'}×${result.input?.height || '?'}`}
            label="entrée"
          />
        </div>

        <div className="row small muted">
          <span className="chip">{result.algorithm?.group?.toUpperCase()}</span>
          <span className="mono" style={{ fontSize: 11 }}>
            {formatParams(params)}
          </span>
        </div>

        {firstImage && (
          <section className="stack" style={{ gap: 8 }}>
            <div className="section-title">Avant / après — glissez le curseur</div>
            <BeforeAfterSlider
              before={result.input?.preview_url}
              after={firstImage.preview_url}
              beforeLabel="Entrée"
              afterLabel={firstImage.label || 'Sortie'}
            />
          </section>
        )}

        {imageOutputs.length > 0 && (
          <section className="stack" style={{ gap: 8 }}>
            <div className="section-title">Images produites</div>
            <div className="outputs-grid">
              {imageOutputs.map((output, index) => (
                <div className="output-card" key={`${output.filename}-${index}`}>
                  <div className="output-head">
                    <span className="output-label">{output.label || output.filename}</span>
                    <Badge kind="info">{output.output_type || output.format || 'image'}</Badge>
                  </div>
                  <a href={output.download_url} title="Télécharger le fichier PGM/PPM">
                    <img src={output.preview_url} alt={output.label || output.filename} />
                  </a>
                  <div className="spread">
                    <span className="output-file">{output.filename}</span>
                    <span className="output-file">{formatBytes(output.size)}</span>
                  </div>
                  <div className="output-actions">
                    <a className="btn btn-ghost btn-sm" href={output.download_url}>⬇ Source</a>
                    {output.png && (
                      <a
                        className="btn btn-ghost btn-sm"
                        href={api.resultUrl(result.execution_id, output.png)}
                      >
                        ⬇ PNG
                      </a>
                    )}
                    {onUseAsInput && (
                      <button
                        className="btn btn-sm"
                        onClick={() => onUseAsInput(output)}
                        title="Recharger cette sortie comme image d'entrée"
                      >
                        ↪ Entrée
                      </button>
                    )}
                  </div>
                </div>
              ))}
            </div>
          </section>
        )}

        {histogram && (
          <section className="stack" style={{ gap: 8 }}>
            <div className="spread">
              <div className="section-title">Histogramme — {histogram.filename}</div>
              <span className="small muted">
                max {Math.max(...histogram.values)} · {histogram.values.length} classes
              </span>
            </div>
            <HistogramBars values={histogram.values} />
          </section>
        )}

        {jsonOutputs.length > 0 && (
          <section className="stack" style={{ gap: 8 }}>
            <div className="section-title">Données JSON</div>
            {jsonOutputs.map((output, index) => (
              <div key={`${output.filename}-${index}`} className="stack" style={{ gap: 6 }}>
                {output.json_error && (
                  <span className="small text-err">{output.json_error}</span>
                )}
                <JsonView data={output.json} filename={output.filename} />
                {isFlatObject(output.json) && (
                  <KeyValueGrid data={output.json} />
                )}
              </div>
            ))}
          </section>
        )}

        {otherOutputs.length > 0 && (
          <section className="stack" style={{ gap: 6 }}>
            <div className="section-title">Autres fichiers</div>
            {otherOutputs.map((output) => (
              <div className="spread small" key={output.filename}>
                <span className="output-file">{output.filename}</span>
                <a className="btn btn-ghost btn-sm" href={output.download_url}>⬇</a>
              </div>
            ))}
          </section>
        )}

        {result.stderr && (
          <details className="small">
            <summary className="muted">Journal stderr du binaire</summary>
            <pre className="json-view" style={{ padding: 10, marginTop: 6 }}>{result.stderr}</pre>
          </details>
        )}
      </div>
    </Card>
  )
}

/* ------------------------------------------------------------------ slider */

function BeforeAfterSlider({ before, after, beforeLabel, afterLabel }) {
  const [position, setPosition] = useState(50)
  if (!before || !after) return null
  return (
    <div className="compare-frame" style={{ '--pos': `${position}%` }}>
      <img className="compare-img" src={before} alt={beforeLabel} />
      <div className="compare-overlay">
        <img className="compare-img" src={after} alt={afterLabel} />
      </div>
      <div className="compare-divider" aria-hidden="true" />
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
    </div>
  )
}

/* ------------------------------------------------------------- histogramme */

function HistogramBars({ values }) {
  const max = Math.max(...values, 1)
  return (
    <div className="histogram" role="img" aria-label="Histogramme">
      {values.map((value, index) => (
        <span
          key={index}
          style={{ height: `${Math.max((value / max) * 100, 0.5)}%` }}
          title={`valeur ${index} : ${value}`}
        />
      ))}
    </div>
  )
}

/**
 * Cherche un tableau de nombres suffisamment long dans un JSON
 * (bins, counts, histogram…), à n'importe quel niveau.
 */
function findHistogram(data, depth = 0) {
  if (data == null || depth > 4) return null
  if (Array.isArray(data)) {
    const numbers = data.filter((value) => typeof value === 'number')
    if (numbers.length === data.length && data.length >= 8) return data
    return null
  }
  if (typeof data !== 'object') return null

  for (const key of ['bins', 'counts', 'histogram', 'values']) {
    const candidate = data[key]
    if (Array.isArray(candidate) && candidate.length >= 8
      && candidate.every((value) => typeof value === 'number')) {
      return candidate
    }
  }
  for (const value of Object.values(data)) {
    const found = findHistogram(value, depth + 1)
    if (found) return found
  }
  return null
}

function isFlatObject(data) {
  return data != null && typeof data === 'object' && !Array.isArray(data)
    && Object.values(data).every((value) => value === null || typeof value !== 'object')
}

function KeyValueGrid({ data }) {
  return (
    <table className="kv-table">
      <tbody>
        {Object.entries(data).map(([key, value]) => (
          <tr key={key}>
            <th>{key}</th>
            <td>{formatScalar(value)}</td>
          </tr>
        ))}
      </tbody>
    </table>
  )
}
