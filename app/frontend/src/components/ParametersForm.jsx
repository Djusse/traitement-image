import React from 'react'
import { missingImages } from '../services/params'
import ImagePicker from './ImagePicker'
import { Card } from './ui.jsx'

/**
 * Étape 3 — formulaire généré automatiquement depuis `manifest.params`.
 *
 * Types du contrat (§3.4) :
 *   int       → champ numérique borné (min/max/step), curseur si bornes serrées
 *   float     → champ numérique décimal, curseur si la plage est courte
 *   bool      → case à cocher
 *   enum      → liste déroulante
 *   image     → choix parmi les images importées, ou import
 *   image_list→ idem, plusieurs images
 *   string    → champ texte
 */
export default function ParametersForm({
  algorithm,
  image,
  images,
  params,
  onChange,
  onImage,
  onError,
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

  const missing = missingImages(algorithm, params)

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
            disabled={running || disabled || !image || missing.length > 0}
          >
            {running ? <><span className="spinner" /> Exécution…</> : '▶ Exécuter'}
          </button>
        </>
      )}
    >
      <div className="stack">
        <div className="spread small">
          <span className="muted">{algorithm.summary}</span>
          <span className="chip">chapitre {algorithm.chapter}</span>
        </div>

        {schema.length === 0 && (
          <p className="muted small">Aucun paramètre — lancez directement l'exécution.</p>
        )}

        <ParameterFields
          schema={schema}
          params={params}
          onChange={onChange}
          images={images}
          input={image}
          onImage={onImage}
          onError={onError}
          disabled={running || disabled}
        />

        {algorithm.notes && <p className="muted small">{algorithm.notes}</p>}

        {!image && (
          <p className="text-warn small">Importez une image (étape 1) avant d'exécuter.</p>
        )}
        {image && missing.length > 0 && (
          <p className="text-warn small">À choisir avant d'exécuter : {missing.join(', ')}.</p>
        )}
      </div>
    </Card>
  )
}

/** Champs d'un schéma de paramètres, réutilisés par tous les onglets. */
export function ParameterFields({ schema, params, onChange, idPrefix = 'param', ...shared }) {
  return (schema || []).map((param) => (
    <ParameterField
      key={param.name}
      id={`${idPrefix}-${param.name}`}
      param={param}
      value={params[param.name]}
      onChange={(value) => onChange({ ...params, [param.name]: value })}
      {...shared}
    />
  ))
}

function ParameterField({
  id, param, value, onChange, disabled, images, input, onImage, onError, allowPipelineInput,
}) {
  const label = (
    <label className="field-label" htmlFor={id}>
      <span>{param.label || param.name}</span>
      <span className="param-name">{param.name}</span>
    </label>
  )

  switch (param.type) {
    case 'int':
    case 'float': {
      const min = param.min ?? undefined
      const max = param.max ?? undefined
      const step = param.step ?? (param.type === 'int' ? 1 : 'any')
      const useSlider = min != null && max != null && step !== 'any'
        && ((max - min) / step <= 100 || (min === 0 && max === 255))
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
                aria-label={param.label || param.name}
                min={min}
                max={max}
                step={step}
                value={value ?? param.default ?? min}
                onChange={(event) => onChange(event.target.value)}
                disabled={disabled}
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
    case 'image_list':
      return (
        <div className="field">
          {label}
          <ImagePicker
            id={id}
            value={value}
            multiple={param.type === 'image_list'}
            images={images || []}
            input={input}
            onChange={onChange}
            onImage={onImage}
            onError={onError}
            disabled={disabled}
            allowPipelineInput={allowPipelineInput}
          />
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
