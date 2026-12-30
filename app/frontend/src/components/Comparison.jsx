import React, { useCallback, useEffect, useMemo, useState } from 'react'
import { api } from '../services/api'
import { carryImages, defaultParams, flatAlgorithms, missingImages } from '../services/params'
import { ParameterFields } from './ParametersForm'
import { Alert, Badge, Card, Empty, formatTime } from './ui.jsx'

/**
 * Onglet « Comparaison » — applique un algorithme à plusieurs images
 * (8 maximum) et affiche les résultats côte à côte.
 */
export default function Comparison({ images, groups, onError, onImage }) {
  const [selectedIds, setSelectedIds] = useState(() => images.slice(0, 2).map((img) => img.id))
  const [algorithmId, setAlgorithmId] = useState('')
  const [params, setParams] = useState({})
  const [running, setRunning] = useState(false)
  const [error, setError] = useState(null)
  const [result, setResult] = useState(null)

  const algorithms = useMemo(() => flatAlgorithms(groups), [groups])
  const algorithm = algorithms.find((algo) => algo.id === algorithmId) || null

  useEffect(() => {
    if (!algorithmId && algorithms.length > 0) {
      setAlgorithmId(algorithms[0].id)
      setParams(defaultParams(algorithms[0]))
    }
  }, [algorithms, algorithmId])

  const selectAlgorithm = (id) => {
    setAlgorithmId(id)
    const next = algorithms.find((algo) => algo.id === id)
    setParams(carryImages(next, algorithm, params))
    setResult(null)
  }

  const toggleImage = (imageId) => {
    setSelectedIds((current) => {
      if (current.includes(imageId)) return current.filter((id) => id !== imageId)
      if (current.length >= 8) return current
      return [...current, imageId]
    })
  }

  const run = useCallback(async () => {
    if (!algorithmId || selectedIds.length === 0) return
    setRunning(true)
    setError(null)
    try {
      const data = await api.executeBatch({
        imageIds: selectedIds,
        algorithmId,
        params,
      })
      setResult(data)
    } catch (err) {
      setError(err)
      onError?.(err)
    } finally {
      setRunning(false)
    }
  }, [algorithmId, selectedIds, params, onError])

  return (
    <div className="workspace">
      <Card title="Images à comparer" actions={<span className="chip">{selectedIds.length}/8</span>}>
        {images.length === 0 ? (
          <Empty
            icon="🗂️"
            title="Aucune image importée"
            hint="Importez au moins deux images dans l'onglet « Banc de test »."
          />
        ) : (
          <div className="compare-picker">
            {images.map((image) => (
              <button
                key={image.id}
                className={`compare-pick${selectedIds.includes(image.id) ? ' selected' : ''}`}
                onClick={() => toggleImage(image.id)}
                title={`${image.filename} — ${image.width}×${image.height}`}
              >
                <img src={api.imagePreviewUrl(image.id)} alt={image.filename} />
                <span className="compare-pick-name">{image.filename}</span>
                {selectedIds.includes(image.id) && <span className="compare-pick-check">✓</span>}
              </button>
            ))}
          </div>
        )}
      </Card>

      <Card title="Algorithme commun" actions={(
        <button
          className="btn btn-primary"
          onClick={run}
          disabled={running || !algorithmId || selectedIds.length === 0
            || missingImages(algorithm, params).length > 0}
        >
          {running ? <><span className="spinner" /> Exécution…</> : '▶ Comparer'}
        </button>
      )}>
        <div className="stack">
          <div className="field">
            <label className="field-label" htmlFor="compare-algo">Algorithme</label>
            <select
              id="compare-algo"
              className="select"
              value={algorithmId}
              onChange={(event) => selectAlgorithm(event.target.value)}
            >
              {algorithms.map((algo) => (
                <option key={algo.id} value={algo.id}>
                  [{algo.group.toUpperCase()}] {algo.label}
                </option>
              ))}
            </select>
          </div>
          {algorithm && (
            <ParameterFields
              idPrefix="compare"
              schema={algorithm.params}
              params={params}
              onChange={setParams}
              images={images}
              onImage={onImage}
              onError={onError}
              disabled={running}
            />
          )}
          {error && <Alert kind="error" title="Comparaison impossible">{error.message}</Alert>}
        </div>
      </Card>

      {result && (
        <Card
          title="Résultats comparés"
          actions={(
            <span className="row">
              <Badge kind="info">{result.algorithm.label}</Badge>
              <span className="small muted">{result.runs.length} exécutions</span>
            </span>
          )}
        >
          <div className="compare-grid">
            {result.runs.map((run, index) => (
              <CompareRun key={`${run.image_id}-${index}`} run={run} />
            ))}
          </div>
        </Card>
      )}
    </div>
  )
}

function CompareRun({ run }) {
  if (run.status !== 'ok') {
    return (
      <div className="compare-run">
        <Badge kind="err">échec</Badge>
        <span className="compare-run-name"> {run.filename}</span>
        <p className="small text-err" style={{ margin: '6px 0 0' }}>{run.error}</p>
      </div>
    )
  }
  const output = (run.outputs || []).find((item) => item.preview_url)
  return (
    <div className="compare-run">
      <div className="compare-run-head">
        <span className="compare-run-name" title={run.filename}>{run.filename}</span>
        <Badge kind="ok">{formatTime(run.execution_time_ms)}</Badge>
      </div>
      <div className="compare-run-images">
        <figure>
          <img src={run.input_preview_url} alt={`entrée ${run.filename}`} />
          <figcaption>entrée</figcaption>
        </figure>
        <span className="compare-run-arrow">→</span>
        <figure>
          {output ? (
            <a href={output.download_url} title="Télécharger la sortie">
              <img src={output.preview_url} alt={`sortie ${run.filename}`} />
            </a>
          ) : (
            <span className="small muted">pas de sortie image</span>
          )}
          <figcaption>sortie</figcaption>
        </figure>
      </div>
    </div>
  )
}
