import React, { useCallback, useEffect, useRef, useState } from 'react'
import { api } from '../services/api'
import { Badge, Card, Metric, Spinner, formatTime } from './ui.jsx'

const STATES = {
  absent: { label: 'pas livré', kind: 'neutral' },
  to_build: { label: 'à compiler', kind: 'warn' },
  outdated: { label: 'à recompiler', kind: 'warn' },
  ready: { label: 'compilé', kind: 'ok' },
}

const CHECKS = [
  { id: 'tests', title: 'Cas de test' },
  { id: 'validate', title: 'Conformité' },
]

/**
 * Onglet « Lots » : avancement des 12 lots et vérifications du cahier des
 * charges (compilation, tests/cases.json, validate.py).
 */
export default function Lots({ onError, onCatalogChange }) {
  const [data, setData] = useState(null)
  const [busy, setBusy] = useState({})
  const [runningAll, setRunningAll] = useState(false)
  const [open, setOpen] = useState(null)
  const stopRef = useRef(false)

  const load = useCallback(async () => {
    try {
      setData(await api.lots())
    } catch (error) {
      onError?.(error)
    }
  }, [onError])

  useEffect(() => {
    load()
    return () => { stopRef.current = true }
  }, [load])

  const run = async (lotId, action) => {
    setBusy((current) => ({ ...current, [lotId]: action }))
    try {
      const { lot } = await api.runLot(lotId, action)
      setData((current) => ({
        ...current,
        lots: current.lots.map((item) => (item.id === lot.id ? lot : item)),
      }))
      if (action === 'build') await onCatalogChange?.()
      return lot
    } catch (error) {
      onError?.(error)
      return null
    } finally {
      setBusy((current) => ({ ...current, [lotId]: null }))
    }
  }

  const runAll = async () => {
    stopRef.current = false
    setRunningAll(true)
    for (const lot of data.lots) {
      if (stopRef.current) break
      if (lot.state === 'absent') continue
      const built = lot.state === 'ready' ? lot : await run(lot.id, 'build')
      if (!built || built.state !== 'ready') continue
      for (const check of CHECKS) {
        if (!stopRef.current) await run(lot.id, check.id)
      }
    }
    setRunningAll(false)
  }

  if (!data) return <Card title="Lots"><Spinner label="Lecture des lots…" /></Card>

  const delivered = data.lots.filter((lot) => lot.state !== 'absent')
  const verified = delivered.filter((lot) => CHECKS.every(({ id }) => lot.reports[id]?.ok))

  return (
    <Card
      title="Avancement des lots"
      actions={(
        <button className="btn btn-primary" onClick={runAll} disabled={runningAll}>
          {runningAll ? <><span className="spinner" /> Vérification…</> : 'Tout vérifier'}
        </button>
      )}
    >
      <div className="stack">
        <div className="metrics">
          <Metric value={`${data.algorithms}/${data.expected_algorithms}`} label="algorithmes" />
          <Metric value={`${delivered.length}/12`} label="lots livrés" />
          <Metric value={`${verified.length}/${delivered.length}`} label="lots vérifiés sans erreur" />
        </div>

        <div className="table-wrap">
          <table className="data-table lots-table">
            <thead>
              <tr>
                <th>Lot</th>
                <th>Responsable</th>
                <th className="num">Algorithmes</th>
                <th>Binaire</th>
                {CHECKS.map((check) => <th key={check.id}>{check.title}</th>)}
                <th />
              </tr>
            </thead>
            <tbody>
              {data.lots.map((lot) => {
                const state = STATES[lot.state]
                const current = busy[lot.id]
                const locked = Boolean(current) || runningAll
                const failure = lot.reports.build && !lot.reports.build.ok
                return (
                  <React.Fragment key={lot.id}>
                    <tr className={lot.state === 'absent' ? 'lot-absent' : ''}>
                      <td><span className="group-badge">{lot.id}</span> {lot.label}</td>
                      <td>{lot.owner || '—'}</td>
                      <td className="num">{lot.algorithms}/{lot.expected_algorithms}</td>
                      <td>
                        <Badge kind={failure ? 'err' : state.kind}>
                          {failure ? 'échec du build' : state.label}
                        </Badge>
                      </td>
                      {CHECKS.map((check) => (
                        <td key={check.id}>
                          {current === check.id
                            ? <Spinner label="en cours…" />
                            : <Report report={lot.reports[check.id]} />}
                        </td>
                      ))}
                      <td>
                        {lot.state !== 'absent' && (
                          <div className="actions">
                            <button className="btn btn-sm" disabled={locked} onClick={() => run(lot.id, 'build')}>
                              {current === 'build' ? 'Compilation…' : 'Compiler'}
                            </button>
                            <button
                              className="btn btn-sm"
                              disabled={locked || lot.state === 'to_build'}
                              onClick={async () => {
                                for (const check of CHECKS) await run(lot.id, check.id)
                              }}
                            >
                              Vérifier
                            </button>
                            <button
                              className="btn btn-ghost btn-sm"
                              disabled={Object.keys(lot.reports).length === 0}
                              aria-expanded={open === lot.id}
                              onClick={() => setOpen(open === lot.id ? null : lot.id)}
                            >
                              Détails
                            </button>
                          </div>
                        )}
                      </td>
                    </tr>
                    {open === lot.id && (
                      <tr className="lot-detail">
                        <td colSpan={7}><LotDetail reports={lot.reports} /></td>
                      </tr>
                    )}
                  </React.Fragment>
                )
              })}
            </tbody>
          </table>
        </div>
        <p className="small muted">
          « Vérifier » rejoue <code>tests/cases.json</code> puis les critères
          de <code>tools/validate.py</code>. Les résultats sont gardés jusqu'à l'arrêt du serveur.
        </p>
      </div>
    </Card>
  )
}

function Report({ report }) {
  if (!report) return <span className="muted">—</span>
  return <Badge kind={report.ok ? 'ok' : 'err'}>{report.ok ? '✓' : '✕'} {report.summary}</Badge>
}

function LotDetail({ reports }) {
  return (
    <div className="lot-reports">
      {[{ id: 'build', title: 'Compilation' }, ...CHECKS].map(({ id, title }) => {
        const report = reports[id]
        if (!report) return null
        return (
          <section key={id} className="stack">
            <div className="row">
              <strong>{title}</strong>
              <Report report={report} />
              <span className="small muted">{formatTime(report.duration_ms)}</span>
            </div>
            {report.items && (
              <ul className="check-list">
                {report.items.map((item, index) => (
                  <li key={index} className={item.ok ? '' : 'text-err'}>
                    <span aria-hidden="true">{item.ok ? '✓' : '✕'}</span>
                    <span>
                      {item.label}
                      {item.problems.map((problem) => <small key={problem}>{problem}</small>)}
                    </span>
                  </li>
                ))}
              </ul>
            )}
            {(!report.items || !report.ok) && report.log && (
              <details className="small" open={!report.ok && !report.items?.length}>
                <summary className="muted">Journal</summary>
                <pre className="log">{report.log}</pre>
              </details>
            )}
          </section>
        )
      })}
    </div>
  )
}
