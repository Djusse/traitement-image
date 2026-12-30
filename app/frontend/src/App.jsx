import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react'
import { api } from './services/api'
import {
  carryImages, defaultParams, findAlgorithm, referencedImages,
} from './services/params'
import AlgorithmSelector from './components/AlgorithmSelector'
import Comparison from './components/Comparison'
import History from './components/History'
import ImageUploader from './components/ImageUploader'
import Lots from './components/Lots'
import ParametersForm from './components/ParametersForm'
import Pipeline from './components/Pipeline'
import ResultViewer from './components/ResultViewer'
import { Alert, Badge, Spinner, formatTime } from './components/ui.jsx'

const RECENT_IMAGES = 60

const TABS = [
  { id: 'bench', label: 'Banc de test', icon: '🧪' },
  { id: 'compare', label: 'Comparaison', icon: '🆚' },
  { id: 'pipeline', label: 'Pipeline', icon: '🔗' },
  { id: 'history', label: 'Historique', icon: '🗒️' },
  { id: 'lots', label: 'Lots', icon: '✅' },
]

export default function App() {
  const [groups, setGroups] = useState([])
  const [summary, setSummary] = useState(null)
  const [images, setImages] = useState([])
  const [image, setImage] = useState(null)
  const [algorithmId, setAlgorithmId] = useState('')
  const [params, setParams] = useState({})
  const [result, setResult] = useState(null)
  const [running, setRunning] = useState(false)
  const [error, setError] = useState(null)
  const [tab, setTab] = useState('bench')
  const [booting, setBooting] = useState(true)
  const [historyKey, setHistoryKey] = useState(0)
  const [toasts, setToasts] = useState([])
  const toastId = useRef(0)

  const algorithm = useMemo(
    () => findAlgorithm(groups, algorithmId),
    [groups, algorithmId],
  )

  const notify = useCallback((message, kind = 'success') => {
    toastId.current += 1
    const id = toastId.current
    setToasts((current) => [...current, { id, message, kind }])
    window.setTimeout(() => {
      setToasts((current) => current.filter((toast) => toast.id !== id))
    }, 4200)
  }, [])

  const handleError = useCallback((err) => {
    setError(err)
    notify(err?.message || 'Erreur inattendue', 'error')
  }, [notify])

  const loadCatalog = useCallback(async () => {
    const data = await api.algorithms()
    setGroups(data.groups || [])
    setSummary(data.summary || null)
    return data
  }, [])

  const loadImages = useCallback(async () => {
    try {
      const data = await api.images(RECENT_IMAGES)
      setImages(data.images || [])
    } catch {
      /* la liste des images récentes est optionnelle */
    }
  }, [])

  useEffect(() => {
    let alive = true
    ;(async () => {
      try {
        await loadCatalog()
        await loadImages()
      } catch (err) {
        if (alive) setError(err)
      } finally {
        if (alive) setBooting(false)
      }
    })()
    return () => { alive = false }
  }, [loadCatalog, loadImages])

  const selectAlgorithm = useCallback((algo) => {
    setAlgorithmId(algo.id)
    setParams((current) => carryImages(algo, algorithm, current))
    setResult(null)
    setError(null)
  }, [algorithm])

  /** Ajoute une image à la liste sans changer l'image d'entrée. */
  const rememberImage = useCallback((added) => {
    setImages((current) => [
      added,
      ...current.filter((item) => item.id !== added.id),
    ].slice(0, RECENT_IMAGES))
  }, [])

  const handleImage = useCallback((nextImage) => {
    setImage(nextImage)
    setError(null)
    rememberImage(nextImage)
  }, [rememberImage])

  const run = useCallback(async () => {
    if (!image || !algorithm) return
    setRunning(true)
    setError(null)
    try {
      const data = await api.execute({
        imageId: image.id,
        algorithmId: algorithm.id,
        params,
      })
      setResult({ ...data, references: referencedImages(algorithm, params) })
      setHistoryKey((key) => key + 1)
      notify(`${algorithm.label} exécuté en ${formatTime(data.execution_time_ms)}`)
    } catch (err) {
      setResult(null)
      handleError(err)
    } finally {
      setRunning(false)
    }
  }, [image, algorithm, params, notify, handleError])

  const resetParams = useCallback(() => {
    if (algorithm) setParams(defaultParams(algorithm))
  }, [algorithm])

  /** Recharge une sortie (PNG) comme nouvelle image d'entrée. */
  const useAsInput = useCallback(async (output) => {
    const url = normalizeUrl(output?.preview_url || output?.download_url)
    if (!url) return
    try {
      notify('Chargement de la sortie comme entrée…', 'info')
      const response = await fetch(url)
      if (!response.ok) throw new Error(`téléchargement impossible (${response.status})`)
      const blob = await response.blob()
      const filename = output.png || output.filename || 'sortie.png'
      const file = new File([blob], filename, { type: blob.type || 'image/png' })
      const data = await api.uploadImage(file)
      handleImage(data.image)
      setTab('bench')
      notify('Sortie chargée comme image d\'entrée')
    } catch (err) {
      handleError(err instanceof Error ? { message: err.message } : err)
    }
  }, [handleImage, handleError, notify])

  /** Recharge une exécution de l'historique dans le banc de test. */
  const rerun = useCallback(async (execution) => {
    const algo = findAlgorithm(groups, execution.algorithm_id)
    if (!algo) {
      notify(`${execution.algorithm_label} n'est plus disponible`, 'error')
      return
    }
    try {
      const data = await api.image(execution.image_id)
      handleImage(data.image)
      setAlgorithmId(algo.id)
      setParams({ ...defaultParams(algo), ...execution.params })
      setResult(null)
      setTab('bench')
    } catch (err) {
      handleError(err)
    }
  }, [groups, handleImage, handleError, notify])

  const refreshRegistry = useCallback(async () => {
    try {
      setBooting(true)
      await api.refreshRegistry()
      await loadCatalog()
      notify('Liste des algorithmes actualisée')
    } catch (err) {
      handleError(err)
    } finally {
      setBooting(false)
    }
  }, [loadCatalog, handleError, notify])

  const availableCount = summary?.total_algorithms ?? 0
  const groupCount = summary?.total_groups ?? groups.length
  const imageChannels = image?.channels || null
  const incompatible = algorithm && image
    ? (algorithm.input === 'rgb' && image.channels !== 3)
      || (algorithm.input === 'gray' && image.channels === 3)
    : false

  return (
    <div className="app-shell">
      <header className="app-header">
        <div className="brand">
          <span className="brand-mark">🖼️</span>
          <div>
            <div className="brand-title">Traitement d'Image — Banc de test</div>
            <div className="brand-sub">
              {availableCount} algorithmes dans {groupCount} lot{groupCount > 1 ? 's' : ''}
            </div>
          </div>
        </div>

        <nav className="header-tabs" aria-label="Sections">
          {TABS.map((item) => (
            <button
              key={item.id}
              className={`header-tab${tab === item.id ? ' active' : ''}`}
              onClick={() => setTab(item.id)}
            >
              <span aria-hidden="true">{item.icon}</span> {item.label}
            </button>
          ))}
        </nav>

        <div className="header-actions">
          <Badge kind={summary ? 'ok' : 'warn'}>
            <span className={`status-dot ${summary ? 'ok' : 'err'}`} />
            {summary ? 'API connectée' : 'hors ligne'}
          </Badge>
          <button className="btn btn-ghost btn-sm" onClick={refreshRegistry} disabled={booting} title="Relire les lots compilés">
            ↻ Actualiser
          </button>
        </div>
      </header>

      {booting && (
        <div style={{ padding: '10px 24px' }}>
          <Spinner label="Chargement du catalogue d'algorithmes…" />
        </div>
      )}

      {error && !image && tab === 'bench' && (
        <div style={{ padding: '14px 24px 0' }}>
          <Alert kind="error" title="Erreur">{error.message}</Alert>
        </div>
      )}

      {tab === 'bench' ? (
        <main className="app-main">
          <aside className="sidebar">
            <ImageUploader image={image} onImage={handleImage} onError={handleError} />
            <AlgorithmSelector
              groups={groups}
              selectedId={algorithmId}
              onSelect={selectAlgorithm}
              imageChannels={imageChannels}
            />
            {images.length > 1 && (
              <div className="card">
                <div className="card-head">
                  <h2 className="card-title">Images récentes</h2>
                </div>
                <div className="card-body tight">
                  <div className="recent-list">
                    {images.map((item) => (
                      <button
                        key={item.id}
                        className={`recent-item${image?.id === item.id ? ' selected' : ''}`}
                        onClick={() => setImage(item)}
                        title={`${item.filename} — ${item.width}×${item.height}`}
                      >
                        <img src={api.imagePreviewUrl(item.id)} alt={item.filename} />
                        <span>{item.filename}</span>
                      </button>
                    ))}
                  </div>
                </div>
              </div>
            )}
          </aside>

          <section className="workspace">
            {incompatible && (
              <Alert kind="warn" title="Entrée incompatible">
                Cet algorithme attend une image {algorithm.input === 'rgb' ? 'couleur' : 'en niveaux de gris'} ;
                l'image importée est {image.channels === 3 ? 'couleur' : 'en gris'}.
              </Alert>
            )}

            <ParametersForm
              algorithm={algorithm}
              image={image}
              images={images}
              params={params}
              onChange={setParams}
              onImage={rememberImage}
              onError={handleError}
              onRun={run}
              onReset={resetParams}
              running={running}
              disabled={!algorithm || incompatible}
            />

            {error && (
              <Alert kind="error" title="Exécution impossible">
                <div>{error.message}</div>
                {Array.isArray(error.details) && (
                  <ul>
                    {error.details.map((detail, index) => <li key={index}>{detail}</li>)}
                  </ul>
                )}
                {error.details?.stderr && (
                  <pre className="mono small" style={{ whiteSpace: 'pre-wrap', margin: '6px 0 0' }}>
                    {error.details.stderr}
                  </pre>
                )}
              </Alert>
            )}

            <ResultViewer result={result} onUseAsInput={useAsInput} />
          </section>
        </main>
      ) : (
        <main className="app-main single">
          {tab === 'compare' && (
            <Comparison
              images={images}
              groups={groups}
              onError={handleError}
              onImage={rememberImage}
            />
          )}
          {tab === 'pipeline' && (
            <Pipeline
              image={image}
              images={images}
              groups={groups}
              onError={handleError}
              onImage={rememberImage}
              onUseAsInput={useAsInput}
            />
          )}
          {tab === 'history' && (
            <History
              onError={handleError}
              onUseAsInput={useAsInput}
              onRerun={rerun}
              refreshKey={historyKey}
            />
          )}
          {tab === 'lots' && (
            <Lots onError={handleError} onCatalogChange={loadCatalog} />
          )}
        </main>
      )}

      <footer className="footer">
        <span>
          Interface de test — algos compilés via <code>algos/mXX/build.sh</code>, catalogue{' '}
          <code>registry.json</code> généré par <code>tools/scan.py</code>.
        </span>
        <span>Flask · React · SQLite</span>
      </footer>

      <div className="toast-container" aria-live="polite">
        {toasts.map((toast) => (
          <div key={toast.id} className={`toast ${toast.kind}`}>{toast.message}</div>
        ))}
      </div>
    </div>
  )
}

function normalizeUrl(url) {
  if (!url) return ''
  if (url.startsWith('http')) return url
  return url.startsWith('/api') ? url : `/api${url}`
}
