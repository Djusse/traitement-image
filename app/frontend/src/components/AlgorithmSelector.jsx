import React, { useMemo, useState } from 'react'
import { Card, Empty } from './ui.jsx'

/**
 * Étape 2 — sélection de l'algorithme.
 * Arborescence par lot, recherche plein texte, badge « bonus » et lots
 * non compilés grisés.
 */
export default function AlgorithmSelector({ groups, selectedId, onSelect, imageChannels }) {
  const [query, setQuery] = useState('')
  const [openGroups, setOpenGroups] = useState({})

  const filtered = useMemo(() => {
    const needle = query.trim().toLowerCase()
    return (groups || []).map((group) => {
      const algorithms = (group.algorithms || []).filter((algo) => {
        if (!needle) return true
        return `${algo.id} ${algo.label} ${algo.summary || ''} ${group.id}`
          .toLowerCase()
          .includes(needle)
      })
      return { ...group, algorithms }
    }).filter((group) => group.algorithms.length > 0)
  }, [groups, query])

  const total = filtered.reduce((sum, group) => sum + group.algorithms.length, 0)

  // Une recherche déplie tout ; sinon seul le lot de l'algorithme choisi est
  // ouvert, sauf si l'utilisateur en a décidé autrement.
  const isGroupOpen = (group) => Boolean(query.trim()) || (openGroups[group.id]
    ?? group.algorithms.some((algo) => algo.id === selectedId))

  const toggle = (group) => {
    setOpenGroups((current) => ({ ...current, [group.id]: !isGroupOpen(group) }))
  }

  const incompatible = (algo) => {
    if (!imageChannels) return false
    if (algo.input === 'rgb' && imageChannels !== 3) return 'couleur requise'
    if (algo.input === 'gray' && imageChannels === 3) return 'gris requis'
    return false
  }

  return (
    <Card
      title="Algorithme"
      step={2}
      actions={<span className="chip">{total} dispo.</span>}
    >
      <div className="stack">
        <div className="search-box">
          <input
            className="input"
            placeholder="Rechercher (nom, id, description)…"
            value={query}
            onChange={(event) => setQuery(event.target.value)}
            aria-label="Rechercher un algorithme"
          />
        </div>

        {total === 0 && (
          <Empty
            icon="🔎"
            title={groups?.length ? 'Aucun résultat' : 'Aucun algorithme'}
            hint={groups?.length
              ? 'Essayez un autre terme de recherche.'
              : 'Lancez `python3 tools/scan.py` après avoir compilé les lots.'}
          />
        )}

        <div className="group-list">
          {filtered.map((group) => {
            const isOpen = isGroupOpen(group)
            return (
              <div className="group-block" key={group.id}>
                <button
                  className={`group-toggle${isOpen ? ' open' : ''}`}
                  onClick={() => toggle(group)}
                  aria-expanded={isOpen}
                >
                  <span className={`group-badge${group.available ? '' : ' off'}`}>{group.id}</span>
                  <span>{group.label}</span>
                  <span className="group-count">{group.algorithms.length}</span>
                  <span className="caret">▶</span>
                </button>

                {isOpen && (
                  <div className="algo-list">
                    {group.algorithms.map((algo) => {
                      const reason = incompatible(algo)
                      const disabled = !group.available || Boolean(reason)
                      return (
                        <button
                          key={algo.id}
                          className={[
                            'algo-item',
                            selectedId === algo.id ? 'selected' : '',
                            disabled ? 'disabled' : '',
                          ].join(' ')}
                          onClick={() => !disabled && onSelect(algo)}
                          disabled={disabled}
                          title={reason || (group.available ? algo.summary : 'Lot non compilé')}
                        >
                          <span className="algo-label">
                            {algo.label}
                            {algo.status === 'bonus' && <span className="tag">bonus</span>}
                            {reason && <span className="tag" style={{ background: 'var(--err-soft)', color: 'var(--err)' }}>{reason}</span>}
                          </span>
                          <span className="algo-summary">{algo.summary}</span>
                        </button>
                      )
                    })}
                  </div>
                )}
              </div>
            )
          })}
        </div>
      </div>
    </Card>
  )
}
