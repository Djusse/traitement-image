import React, { useCallback, useEffect, useState } from 'react'
import { api } from '../services/api'
import { formatParams } from '../services/params'
import {
  Alert,
  Badge,
  Card,
  Empty,
  JsonView,
  Metric,
  Spinner,
  formatDate,
  formatTime,
} from './ui.jsx'

const PAGE_SIZE = 20

/** Onglet « Historique » — table des exécutions persistées en SQLite. */
export default function History({ onError, onUseAsInput, onRerun, refreshKey = 0 }) {
  const [items, setItems] = useState([])
  const [total, setTotal] = useState(0)
  const [offset, setOffset] = useState(0)
  const [stats, setStats] = useState(null)
  const [loading, setLoading] = useState(false)
  const [error, setError] = useState(null)
  const [detail, setDetail] = useState(null)
  const [busyId, setBusyId] = useState(null)

  const load = useCallback(async (nextOffset = 0) => {
    setLoading(true)
    setError(null)
    try {
      const data = await api.history(PAGE_SIZE, nextOffset)
      setItems(data.history || [])
      setTotal(data.total || 0)
      setStats(data.stats || null)
      setOffset(nextOffset)
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setLoading(false)
    }
  }, [onError])

  useEffect(() => { load(0) }, [load, refreshKey])

  const openDetail = async (id) => {
    setBusyId(id)
    try {
      const data = await api.historyItem(id)
      setDetail(data.execution)
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setBusyId(null)
    }
  }

  const remove = async (id) => {
    if (!window.confirm('Supprimer cette exécution et ses fichiers de sortie ?')) return
    setBusyId(id)
    try {
      await api.deleteHistoryItem(id)
      if (detail?.id === id) setDetail(null)
      await load(Math.min(offset, Math.max(total - 1, 0)))
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setBusyId(null)
    }
  }

  const clearAll = async () => {
    if (!window.confirm('Vider tout l\'historique ? Les fichiers de sortie seront supprimés.')) return
    setLoading(true)
    try {
      await api.clearHistory()
      setDetail(null)
      await load(0)
    } catch (err) {
      setError(err.message)
      onError?.(err)
    } finally {
      setLoading(false)
    }
  }

  const pages = Math.max(Math.ceil(total / PAGE_SIZE), 1)
  const page = Math.floor(offset / PAGE_SIZE) + 1

  return (
    <div className="workspace">
      <Card
        title="Historique des exécutions"
        actions={(
          <>
            <a className="btn btn-ghost btn-sm" href={api.reportUrl()} title="Rapport texte">
              ⬇ Rapport
            </a>
            <button className="btn btn-ghost btn-sm" onClick={() => load(offset)} disabled={loading}>
              ↻ Actualiser
            </button>
            <button className="btn btn-danger btn-sm" onClick={clearAll} disabled={loading || total === 0}>
              Tout effacer
            </button>
          </>
        )}
      >
        <div className="stack">
          {stats && (
            <div className="metrics">
              <Metric value={stats.executions} label="exécutions" />
              <Metric value={stats.successful} label="réussies" />
              <Metric value={stats.failed} label="échecs" />
              <Metric value={stats.images} label="images" />
              <Metric value={stats.average_ms != null ? formatTime(stats.average_ms) : '—'} label="durée moy." />
            </div>
          )}

          {error && <Alert kind="error" title="Chargement impossible">{error}</Alert>}

          {loading && items.length === 0 && <Spinner label="Lecture de la base…" />}

          {!loading && items.length === 0 && (
            <Empty
              icon="🗒️"
              title="Historique vide"
              hint="Les exécutions lancées depuis le banc de test apparaîtront ici."
            />
          )}

          {items.length > 0 && (
            <div className="table-wrap">
              <table className="data-table">
                <thead>
                  <tr>
                    <th>Image</th>
                    <th>Sortie</th>
                    <th>Algorithme</th>
                    <th>Paramètres</th>
                    <th className="num">Durée</th>
                    <th>Statut</th>
                    <th>Date</th>
                    <th />
                  </tr>
                </thead>
                <tbody>
                  {items.map((item) => (
                    <tr key={item.id}>
                      <td>
                        <div className="row" style={{ gap: 8, flexWrap: 'nowrap' }}>
                          {item.input_preview_url && (
                            <img
                              className="history-thumb"
                              src={item.input_preview_url}
                              alt="entrée"
                              loading="lazy"
                            />
                          )}
                          <span className="output-file" title={item.input_path}>
                            {shortPath(item.input_path)}
                          </span>
                        </div>
                      </td>
                      <td>
                        {item.output_preview_url ? (
                          <img
                            className="history-thumb"
                            src={resultUrl(item.output_preview_url)}
                            alt="sortie"
                            loading="lazy"
                          />
                        ) : (
                          <span className="muted small">—</span>
                        )}
                      </td>
                      <td>
                        <div className="stack" style={{ gap: 1 }}>
                          <span>{item.algorithm_label}</span>
                          <span className="output-file">
                            {item.algorithm_group?.toUpperCase()} · {item.algorithm_id}
                          </span>
                        </div>
                      </td>
                      <td>
                        <span className="output-file">{formatParams(item.readable_params)}</span>
                      </td>
                      <td className="num">{formatTime(item.execution_time_ms)}</td>
                      <td>
                        <Badge kind={item.status === 'ok' ? 'ok' : 'err'}>
                          {item.status}
                        </Badge>
                      </td>
                      <td className="small muted">{formatDate(item.timestamp)}</td>
                      <td>
                        <div className="actions">
                          {onRerun && item.image_id && (
                            <button
                              className="btn btn-sm"
                              onClick={() => onRerun(item)}
                              title="Recharger l'image, l'algorithme et les paramètres"
                            >
                              Reprendre
                            </button>
                          )}
                          <button
                            className="btn btn-ghost btn-sm"
                            onClick={() => openDetail(item.id)}
                            disabled={busyId === item.id}
                          >
                            Détails
                          </button>
                          <button
                            className="btn btn-ghost btn-sm"
                            onClick={() => remove(item.id)}
                            disabled={busyId === item.id}
                            title="Supprimer"
                          >
                            ✕
                          </button>
                        </div>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          )}

          {total > PAGE_SIZE && (
            <div className="spread">
              <span className="small muted">
                {offset + 1}–{Math.min(offset + PAGE_SIZE, total)} sur {total}
              </span>
              <div className="row">
                <button
                  className="btn btn-sm"
                  onClick={() => load(Math.max(offset - PAGE_SIZE, 0))}
                  disabled={loading || offset === 0}
                >
                  ← Précédent
                </button>
                <span className="small muted">page {page}/{pages}</span>
                <button
                  className="btn btn-sm"
                  onClick={() => load(offset + PAGE_SIZE)}
                  disabled={loading || offset + PAGE_SIZE >= total}
                >
                  Suivant →
                </button>
              </div>
            </div>
          )}
        </div>
      </Card>

      {detail && (
        <Card
          title={`Exécution ${detail.id}`}
          actions={(
            <button className="btn btn-ghost btn-sm" onClick={() => setDetail(null)}>Fermer</button>
          )}
        >
          <div className="stack">
            <div className="metrics">
              <Metric value={detail.algorithm_label} label="algorithme" />
              <Metric value={formatTime(detail.execution_time_ms)} label="durée" />
              <Metric value={detail.outputs?.length || 0} label="sorties" />
              <Metric value={formatDate(detail.timestamp)} label="date" />
            </div>
            <KeyValue rows={[
              ['lot', detail.algorithm_group],
              ['identifiant', detail.algorithm_id],
              ['statut', detail.status],
              ['paramètres', formatParams(detail.readable_params)],
              ['entrée', detail.input_path],
              ['dossier', detail.work_dir],
              ...(detail.error_message ? [['erreur', detail.error_message]] : []),
            ]} />

            {detail.outputs?.length > 0 && (
              <div className="outputs-grid">
                {detail.outputs.map((output) => (
                  <div className="output-card" key={output.filename}>
                    <div className="output-head">
                      <span className="output-label">{output.label || output.filename}</span>
                      <span className="output-file">{output.filename}</span>
                    </div>
                    {output.preview_url && (
                      <img src={resultUrl(output.preview_url)} alt={output.filename} />
                    )}
                    {output.json != null && <JsonView data={output.json} />}
                    <div className="output-actions">
                      <a className="btn btn-ghost btn-sm" href={resultUrl(output.download_url)}>⬇</a>
                      {onUseAsInput && output.png && (
                        <button
                          className="btn btn-sm"
                          onClick={() => onUseAsInput({
                            ...output,
                            preview_url: output.preview_url,
                            download_url: output.download_url,
                            filename: output.png,
                          })}
                        >
                          ↪ Entrée
                        </button>
                      )}
                    </div>
                  </div>
                ))}
              </div>
            )}
          </div>
        </Card>
      )}
    </div>
  )
}

function KeyValue({ rows }) {
  return (
    <table className="kv-table">
      <tbody>
        {rows.filter(([, value]) => value != null && value !== '').map(([key, value]) => (
          <tr key={key}><th>{key}</th><td>{String(value)}</td></tr>
        ))}
      </tbody>
    </table>
  )
}

/** Les URLs stockées sont absolues (`/api/...`) ; on évite le double préfixe. */
function resultUrl(url) {
  if (!url) return ''
  return url.startsWith('/api') ? url : `/api${url}`
}

function shortPath(path) {
  if (!path) return '—'
  const parts = String(path).split('/')
  return parts[parts.length - 1]
}
