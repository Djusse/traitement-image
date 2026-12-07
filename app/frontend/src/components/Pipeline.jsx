import React, { useCallback, useEffect, useMemo, useState } from 'react'
import { api } from '../services/api'
import { defaultParams, flatAlgorithms, formatParams } from '../services/params'
import { Alert, Badge, Card, Empty, Spinner, formatTime } from './ui.jsx'

/**
 * Onglet « Pipeline » — enchaînement d'algorithmes sur une image.
 * Chaque étape utilise les paramètres par défaut du manifeste (éditables
 * dans le banc de test) ; l'exécution est entièrement réalisée côté backend.
 */
export default function Pipeline({ image, groups, onError, onUseAsInput }) {
  const algorithms = useMemo(() => flatAlgorithms(groups), [groups])
  const [steps, setSteps] = useState([])
  const [algorithmId, setAlgorithmId] = useState('')
  const [running, setRunning] = useState(false)
  const [error, setError] = useState(null)
  const [result, setResult] = useState(null)
  const [saved, setSaved] = useState([])
  const [name, setName] = useState('')
  const [loadingSaved, setLoadingSaved] = useState(false)
  const [busy, setBusy] = useState(false)

  useEffect(() => {
    if (!algorithmId && algorithms.length > 0) setAlgorithmId(algorithms[0].id)
  }, [algorithms, algorithmId])

  const loadSaved = useCallback(async () => {
    setLoadingSaved(true)
    try {
      const data = await api.pipelines()
      setSaved(data.pipelines || [])
    } catch (err) {
      setError(err.message)
    } finally {
      setLoadingSaved(false)
    }
  }, [])

  useEffect(() => { loadSaved() }, [loadSaved])

  const addStep = () => {
    const algo = algorithms.find((item) => item.id === algorithmId)
    if (!algo) return
    setSteps((current) => [
      ...current,
      { algorithm_id: algo.id, label: algo.label, params: defaultParams(algo) },
    ])
  }

  const removeStep = (index) => {
    setSteps((current) => current.filter((_, position) => position !== index))
  }

  const moveStep = (index, delta) => {
    setSteps((current) => {
      const next = [...current]
      const target = index + delta
      if (target < 0 || target >= next.length) return current
      ;[next[index], next[target]] = [next[target], next[index]]
      return next
    })
  }

  const run = async () => {
    if (!image || steps.length === 0) return
    setRunning(true)
    setError(null)
    setResult(null)
    try {
      const data = await api.runPipeline({
        imageId: image.id,
        steps: steps.map((step) => ({ algorithm_id: step.algorithm_id, params: step.params })),
      })
      setResult(data)
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setRunning(false)
    }
  }

  const savePipeline = async () => {
    const trimmed = name.trim()
    if (!trimmed || steps.length === 0) return
    setBusy(true)
    try {
      await api.createPipeline({
        name: trimmed,
        description: steps.map((step) => step.label).join(' → '),
        steps: steps.map((step) => ({ algorithm_id: step.algorithm_id, params: step.params })),
      })
      setName('')
      await loadSaved()
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setBusy(false)
    }
  }

  const useSaved = (pipeline) => {
    setSteps((pipeline.steps || []).map((step) => {
      const algo = algorithms.find((item) => item.id === step.algorithm_id)
      return {
        algorithm_id: step.algorithm_id,
        label: algo?.label || step.algorithm_id,
        params: { ...defaultParams(algo), ...(step.params || {}) },
      }
    }))
    setResult(null)
  }

  const removeSaved = async (pipeline) => {
    if (!window.confirm(`Supprimer le pipeline « ${pipeline.name} » ?`)) return
    try {
      await api.deletePipeline(pipeline.id)
      await loadSaved()
    } catch (err) {
      setError(err.message)
    }
  }

  return (
    <div className="workspace">
      <Card
        title="Construire le pipeline"
        actions={(
          <button
            className="btn btn-primary"
            onClick={run}
            disabled={running || !image || steps.length === 0}
            title={!image ? 'Importez d\'abord une image' : ''}
          >
            {running ? <><span className="spinner" /> Exécution…</> : '▶ Exécuter le pipeline'}
          </button>
        )}
      >
        <div className="stack">
          {!image && (
            <Alert kind="warn" title="Aucune image d'entrée">
              Importez une image dans l'onglet « Banc de test » pour exécuter un pipeline.
            </Alert>
          )}

          <div className="row" style={{ alignItems: 'flex-end' }}>
            <div className="field" style={{ flex: 1, minWidth: 220 }}>
              <label className="field-label" htmlFor="pipeline-algo">Algorithme à ajouter</label>
              <select
                id="pipeline-algo"
                className="select"
                value={algorithmId}
                onChange={(event) => setAlgorithmId(event.target.value)}
              >
                {algorithms.map((algo) => (
                  <option key={algo.id} value={algo.id}>
                    [{algo.group.toUpperCase()}] {algo.label}
                  </option>
                ))}
              </select>
            </div>
            <button className="btn" onClick={addStep} disabled={!algorithmId}>
              + Ajouter l'étape
            </button>
          </div>

          {steps.length === 0 ? (
            <Empty
              icon="🔗"
              title="Pipeline vide"
              hint="Ajoutez des étapes : la sortie de chacune alimente la suivante."
            />
          ) : (
            <div className="pipeline-steps">
              {steps.map((step, index) => (
                <React.Fragment key={`${step.algorithm_id}-${index}`}>
                  <div className="pipeline-step">
                    <span className="step-index">{index + 1}</span>
                    <div>
                      <div className="step-name">{step.label}</div>
                      <div className="step-params">
                        {step.algorithm_id} · {formatParams(step.params)}
                      </div>
                    </div>
                    <div className="row" style={{ gap: 4 }}>
                      <button
                        className="btn btn-ghost btn-sm"
                        onClick={() => moveStep(index, -1)}
                        disabled={index === 0}
                        title="Monter"
                      >
                        ↑
                      </button>
                      <button
                        className="btn btn-ghost btn-sm"
                        onClick={() => moveStep(index, 1)}
                        disabled={index === steps.length - 1}
                        title="Descendre"
                      >
                        ↓
                      </button>
                      <button
                        className="btn btn-ghost btn-sm"
                        onClick={() => removeStep(index)}
                        title="Retirer l'étape"
                      >
                        ✕
                      </button>
                    </div>
                  </div>
                  {index < steps.length - 1 && <div className="pipeline-arrow">▼</div>}
                </React.Fragment>
              ))}
            </div>
          )}

          <div className="row" style={{ alignItems: 'flex-end' }}>
            <div className="field" style={{ flex: 1, minWidth: 200 }}>
              <label className="field-label" htmlFor="pipeline-name">Nom du pipeline</label>
              <input
                id="pipeline-name"
                className="input"
                placeholder="Ex. Prétraitement contours"
                value={name}
                onChange={(event) => setName(event.target.value)}
              />
            </div>
            <button
              className="btn"
              onClick={savePipeline}
              disabled={busy || !name.trim() || steps.length === 0}
            >
              💾 Enregistrer
            </button>
          </div>

          {error && <Alert kind="error" title="Erreur">{error}</Alert>}
        </div>
      </Card>

      <Card title="Pipelines enregistrés" actions={<span className="chip">{saved.length}</span>}>
        {loadingSaved && <Spinner label="Chargement…" />}
        {!loadingSaved && saved.length === 0 && (
          <p className="muted small">Aucun pipeline enregistré pour l'instant.</p>
        )}
        <div className="stack">
          {saved.map((pipeline) => (
            <div className="pipeline-step" key={pipeline.id}>
              <span className="step-index">{pipeline.steps_count}</span>
              <div>
                <div className="step-name">{pipeline.name}</div>
                <div className="step-params">{pipeline.description || '—'}</div>
              </div>
              <div className="row" style={{ gap: 4 }}>
                <button className="btn btn-sm" onClick={() => useSaved(pipeline)}>Charger</button>
                <button className="btn btn-ghost btn-sm" onClick={() => removeSaved(pipeline)}>✕</button>
              </div>
            </div>
          ))}
        </div>
      </Card>

      {result && (
        <Card
          title="Exécution du pipeline"
          actions={(
            <span className="row">
              <Badge kind="ok">succès</Badge>
              <span className="small muted">{formatTime(result.total_time_ms)}</span>
            </span>
          )}
        >
          <div className="pipeline-steps">
            {result.steps.map((step) => {
              const output = (step.outputs || []).find((item) => item.preview_url)
              return (
                <div className="pipeline-step" key={step.run_id}>
                  <span className="step-index">{step.step}</span>
                  <div>
                    <div className="step-name">{step.label}</div>
                    <div className="step-params">
                      {formatParams(step.params)} · {formatTime(step.execution_time_ms)}
                    </div>
                  </div>
                  <div className="row" style={{ gap: 6 }}>
                    {output && (
                      <>
                        <img className="history-thumb" src={output.preview_url} alt={step.label} />
                        <a className="btn btn-ghost btn-sm" href={output.download_url}>⬇</a>
                        {onUseAsInput && (
                          <button className="btn btn-ghost btn-sm" onClick={() => onUseAsInput(output)}>
                            ↪ Entrée
                          </button>
                        )}
                      </>
                    )}
                  </div>
                </div>
              )
            })}
          </div>
        </Card>
      )}
    </div>
  )
}
