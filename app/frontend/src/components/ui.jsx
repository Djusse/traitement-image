/** Petits composants d'interface réutilisables. */
import React from 'react'

export function Card({ title, step, actions, children, tight = false, className = '' }) {
  return (
    <section className={`card ${className}`}>
      {(title || actions) && (
        <header className="card-head">
          <h2 className="card-title">
            {step != null && <span className="step-num">{step}</span>}
            {title}
          </h2>
          {actions && <div className="card-actions">{actions}</div>}
        </header>
      )}
      <div className={`card-body${tight ? ' tight' : ''}`}>{children}</div>
    </section>
  )
}

export function Badge({ kind = 'neutral', children }) {
  return <span className={`badge badge-${kind}`}>{children}</span>
}

export function Alert({ kind = 'info', title, children }) {
  const icons = { info: 'ℹ️', warn: '⚠️', error: '⛔', ok: '✅' }
  return (
    <div className={`alert alert-${kind}`} role={kind === 'error' ? 'alert' : 'status'}>
      <span className="alert-icon">{icons[kind] || icons.info}</span>
      <div>
        {title && <div className="alert-title">{title}</div>}
        <div>{children}</div>
      </div>
    </div>
  )
}

export function Empty({ icon = '🖼️', title, hint }) {
  return (
    <div className="empty">
      <span className="empty-icon">{icon}</span>
      {title && <span className="empty-title">{title}</span>}
      {hint && <span className="empty-hint">{hint}</span>}
    </div>
  )
}

export function Spinner({ label }) {
  return (
    <span className="row small muted">
      <span className="spinner" style={{ borderTopColor: 'var(--accent)' }} />
      {label || 'Chargement…'}
    </span>
  )
}

export function Metric({ value, label }) {
  return (
    <div className="metric">
      <span className="metric-value">{value}</span>
      <span className="metric-label">{label}</span>
    </div>
  )
}

export function JsonView({ data, filename }) {
  const text = typeof data === 'string' ? data : JSON.stringify(data, null, 2)
  return (
    <div className="json-view">
      {filename && (
        <div className="spread" style={{ padding: '7px 12px', borderBottom: '1px solid var(--border)' }}>
          <span className="output-file">{filename}</span>
          <button
            className="btn btn-ghost btn-sm"
            onClick={() => navigator.clipboard?.writeText(text)}
            title="Copier le JSON"
          >
            Copier
          </button>
        </div>
      )}
      <pre>{text}</pre>
    </div>
  )
}

export function KeyValueTable({ data }) {
  const entries = Object.entries(data || {})
  return (
    <table className="kv-table">
      <tbody>
        {entries.map(([key, value]) => (
          <tr key={key}>
            <th>{key}</th>
            <td>{formatScalar(value)}</td>
          </tr>
        ))}
      </tbody>
    </table>
  )
}

export function formatScalar(value) {
  if (value === null || value === undefined) return '—'
  if (typeof value === 'number') {
    return Number.isInteger(value) ? String(value) : value.toFixed(3)
  }
  if (typeof value === 'boolean') return value ? 'true' : 'false'
  if (Array.isArray(value)) {
    if (value.length > 12) return `[${value.length} éléments]`
    return value.map(formatScalar).join(', ')
  }
  if (typeof value === 'object') return JSON.stringify(value)
  return String(value)
}

export function formatBytes(bytes) {
  if (bytes == null) return '—'
  const units = ['o', 'Ko', 'Mo']
  let value = bytes
  let index = 0
  while (value >= 1024 && index < units.length - 1) {
    value /= 1024
    index += 1
  }
  return `${index === 0 ? value : value.toFixed(1)} ${units[index]}`
}

export function formatTime(ms) {
  if (ms == null) return '—'
  if (ms < 1) return '<1 ms'
  if (ms < 1000) return `${ms.toFixed(0)} ms`
  return `${(ms / 1000).toFixed(2)} s`
}

export function formatDate(iso) {
  if (!iso) return '—'
  const date = new Date(iso)
  if (Number.isNaN(date.getTime())) return iso
  return date.toLocaleString('fr-FR', {
    day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit', second: '2-digit',
  })
}
