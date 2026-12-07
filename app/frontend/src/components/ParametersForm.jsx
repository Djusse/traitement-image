import React from 'react'
import { Card } from './ui.jsx'

/**
 * Étape 3 — formulaire généré automatiquement depuis `manifest.params`.
 *
 * Types du contrat (§3.4) :
 *   int       → champ numérique borné (min/max/step), curseur si bornes serrées
 *   float     → champ numérique décimal
 *   bool      → case à cocher
 *   enum      → liste déroulante
 *   image     → sélecteur de fichier (upload immédiat)
 *   image_list→ upload multiple
 *   string    → champ texte
 */
export default function ParametersForm({
  algorithm,
  image,
  params,
  onChange,
  onRun,
  onReset,
  running,
  disabled,
}) {
  if (!algorithm) {
    return (
      <Card title="Paramètres" step={3}>
        <p className="muted small">Sélectionnez un algorithme pour afficher ses paramètres.</p>
      </Card>
    )
  }

  const schema = algorithm.params || []

  const set = (name, value) => onChange({ ...params, [name]: value })

  return (
    <Card
      title="Paramètres"
      step={3}
      actions={(
        <>
          <button
            className="btn btn-ghost btn-sm"
            onClick={onReset}
            disabled={running || schema.length === 0}
            title="Rétablir les valeurs par défaut du manifeste"
          >
            Réinitialiser
          </button>
          <button
            className="btn btn-primary"
            onClick={onRun}
            disabled={running || disabled}
            title={!image ? 'Importez d\'abord une image' : ''}
          >
            {running ? <><span className="spinner" /> Exécution…</> : '▶ Exécuter'}
          </button>
        </>
      )}
    >
      <div className="stack">
        <div className="spread small">
          <span className="muted">{algorithm.summary}</span>
          <span className="chip">classe {algorithm.chapter}</span>
        </div>

        {schema.length === 0 && (
          <p className="muted small">Aucun paramètre — lancez directement l'exécution.</p>
        )}

        {schema.map((param) => (
          <ParameterField
            key={param.name}
            param={param}
            value={params[param.name]}
            onChange={(value) => set(param.name, value)}
            disabled={running || disabled}
          />
        ))}

        {!image && (
          <p className="muted small">⚠️ Importez une image (étape 1) avant d'exécuter.</p>
        )}
      </div>
    </Card>
  )
}

function ParameterField({ param, value, onChange, disabled }) {
  const id = `param-${param.name}`
  const label = (
    <label className="field-label" htmlFor={id}>
      <span>{param.label || param.name}</span>
      <span className="param-name">{param.name}</span>
    </label>
  )

  switch (param.type) {
    case 'int': {
      const min = param.min ?? undefined
      const max = param.max ?? undefined
      const step = param.step ?? 1
      const useSlider = min != null && max != null && (max - min) <= 40
      return (
        <div className="field">
          {label}
          {useSlider ? (
            <div className="range-row">
              <input
                id={id}
                type="range"
                min={min}
                max={max}
                step={step}
                value={value ?? param.default ?? min}
                onChange={(event) => onChange(Number(event.target.value))}
                disabled={disabled}
              />
              <input
                className="range-value"
                type="number"
                min={min}
                max={max}
                step={step}
                value={value ?? param.default ?? min}
                onChange={(event) => onChange(event.target.value)}
                disabled={disabled}
                style={{ width: 62 }}
              />
            </div>
          ) : (
            <input
              id={id}
              className="input"
              type="number"
              min={min}
              max={max}
              step={step}
              value={value ?? param.default ?? ''}
              onChange={(event) => onChange(event.target.value)}
              disabled={disabled}
            />
          )}
          {(min != null || max != null) && (
            <span className="field-hint">
              {min != null ? `min ${min}` : ''}{min != null && max != null ? ' · ' : ''}
              {max != null ? `max ${max}` : ''}
              {param.step ? ` · pas ${param.step}` : ''}
            </span>
          )}
        </div>
      )
    }

    case 'float':
      return (
        <div className="field">
          {label}
          <input
            id={id}
            className="input"
            type="number"
            step={param.step ?? 'any'}
            min={param.min ?? undefined}
            max={param.max ?? undefined}
            value={value ?? param.default ?? ''}
            onChange={(event) => onChange(event.target.value)}
            disabled={disabled}
          />
          {(param.min != null || param.max != null) && (
            <span className="field-hint">
              {param.min != null ? `min ${param.min}` : ''}
              {param.min != null && param.max != null ? ' · ' : ''}
              {param.max != null ? `max ${param.max}` : ''}
            </span>
          )}
        </div>
      )

    case 'bool':
      return (
        <div className="field">
          <div className="checkbox-row">
            <input
              id={id}
              type="checkbox"
              checked={Boolean(value ?? param.default)}
              onChange={(event) => onChange(event.target.checked)}
              disabled={disabled}
            />
            <label htmlFor={id} className="field-label" style={{ margin: 0 }}>
              {param.label || param.name}
              <span className="param-name">{param.name}</span>
            </label>
          </div>
        </div>
      )

    case 'enum':
      return (
        <div className="field">
          {label}
          <select
            id={id}
            className="select"
            value={value ?? param.default ?? param.values?.[0] ?? ''}
            onChange={(event) => onChange(event.target.value)}
            disabled={disabled}
          >
            {(param.values || []).map((option) => (
              <option key={option} value={option}>{option}</option>
            ))}
          </select>
        </div>
      )

    case 'image':
      return (
        <div className="field">
          {label}
          <input
            id={id}
            className="input"
            type="file"
            accept=".png,.jpg,.jpeg,.pgm,.ppm"
            onChange={(event) => onChange(event.target.files?.[0]?.name || '')}
            disabled={disabled}
          />
          <span className="field-hint">Image de référence (PGM/PPM/PNG)</span>
        </div>
      )

    case 'image_list':
      return (
        <div className="field">
          {label}
          <input
            id={id}
            className="input"
            type="file"
            accept=".png,.jpg,.jpeg,.pgm,.ppm"
            multiple
            onChange={(event) =>
              onChange(Array.from(event.target.files || []).map((file) => file.name).join(','))}
            disabled={disabled}
          />
          <span className="field-hint">Plusieurs images, séparées par des virgules</span>
        </div>
      )

    default:
      return (
        <div className="field">
          {label}
          <input
            id={id}
            className="input"
            type="text"
            value={value ?? param.default ?? ''}
            placeholder={param.example || ''}
            onChange={(event) => onChange(event.target.value)}
            disabled={disabled}
          />
          {param.hint && <span className="field-hint">{param.hint}</span>}
        </div>
      )
  }
}
