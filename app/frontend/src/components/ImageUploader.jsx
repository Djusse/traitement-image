import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react'
import { api } from '../services/api'
import { Alert, Card, formatBytes } from './ui.jsx'

const ACCEPT = '.png,.jpg,.jpeg,.pgm,.ppm,.pnm'
const MAX_MB = 10

/** Étape 1 — import de l'image à traiter. */
export default function ImageUploader({ image, onImage, onError }) {
  const inputRef = useRef(null)
  const [dragging, setDragging] = useState(false)
  const [uploading, setUploading] = useState(false)
  const [localError, setLocalError] = useState(null)

  const upload = useCallback(async (file) => {
    if (!file) return
    setLocalError(null)
    if (file.size > MAX_MB * 1024 * 1024) {
      setLocalError(`Fichier trop volumineux (${formatBytes(file.size)}), maximum ${MAX_MB} Mo.`)
      return
    }
    setUploading(true)
    try {
      const data = await api.uploadImage(file)
      onImage(data.image)
    } catch (error) {
      setLocalError(error.message)
      onError?.(error)
    } finally {
      setUploading(false)
    }
  }, [onImage, onError])

  const handleDrop = useCallback((event) => {
    event.preventDefault()
    setDragging(false)
    const file = event.dataTransfer.files?.[0]
    upload(file)
  }, [upload])

  const handleInput = (event) => {
    upload(event.target.files?.[0])
    event.target.value = ''
  }

  return (
    <Card
      title="Image d'entrée"
      step={1}
      actions={image && (
        <button className="btn btn-ghost btn-sm" onClick={() => inputRef.current?.click()}>
          Remplacer
        </button>
      )}
    >
      <input
        ref={inputRef}
        type="file"
        hidden
        accept={ACCEPT}
        onChange={handleInput}
        disabled={uploading}
      />

      {!image && (
        <div
          className={`dropzone${dragging ? ' dragging' : ''}`}
          onClick={() => inputRef.current?.click()}
          onDragOver={(event) => { event.preventDefault(); setDragging(true) }}
          onDragLeave={() => setDragging(false)}
          onDrop={handleDrop}
          role="button"
          tabIndex={0}
          onKeyDown={(event) => { if (event.key === 'Enter' || event.key === ' ') inputRef.current?.click() }}
        >
          <span className="dropzone-icon">{uploading ? '⏳' : '📤'}</span>
          <span className="dropzone-title">
            {uploading ? 'Conversion en PGM/PPM…' : 'Déposer une image ou cliquer pour parcourir'}
          </span>
          <span className="dropzone-hint">PNG, JPEG, PGM, PPM — {MAX_MB} Mo max</span>
        </div>
      )}

      {image && (
        <div className="stack">
          <img
            className="thumb"
            src={api.imagePreviewUrl(image.id)}
            alt={image.filename}
            title={image.filename}
          />
          <dl className="image-meta">
            <div><dt>Fichier</dt><dd title={image.filename}>{image.filename}</dd></div>
            <div><dt>Dimensions</dt><dd>{image.width}×{image.height}</dd></div>
            <div><dt>Type</dt><dd>{image.type || (image.channels === 3 ? 'rgb' : 'gray')}</dd></div>
            <div><dt>Canal</dt><dd>{image.channels === 1 ? 'gris' : 'RGB'}</dd></div>
            <div><dt>Format</dt><dd>{image.format}</dd></div>
            <div><dt>Taille</dt><dd>{formatBytes(image.size)}</dd></div>
          </dl>
          <div className="row">
            <a
              className="btn btn-sm"
              href={api.imageDownloadUrl(image.id)}
              title="Fichier PGM/PPM envoyé au binaire"
            >
              ⬇ PGM/PPM
            </a>
            <a className="btn btn-sm" href={api.imageOriginalUrl(image.id)}>⬇ Original</a>
          </div>
        </div>
      )}

      <div className="sample-row">
        <SampleSelect onImage={onImage} onError={onError} disabled={uploading} />
      </div>

      {localError && (
        <div style={{ marginTop: 12 }}>
          <Alert kind="error" title="Import impossible">{localError}</Alert>
        </div>
      )}
    </Card>
  )
}

let samplesRequest = null

/** Import en un clic d'une image de test du dépôt (`tests/images` des lots). */
export function SampleSelect({ onImage, onError, disabled }) {
  const [samples, setSamples] = useState([])

  useEffect(() => {
    let alive = true
    samplesRequest ||= api.samples()
    samplesRequest
      .then((data) => { if (alive) setSamples(data.samples || []) })
      .catch(() => { samplesRequest = null })
    return () => { alive = false }
  }, [])

  const sources = useMemo(() => {
    const grouped = new Map()
    for (const sample of samples) {
      grouped.set(sample.source, [...(grouped.get(sample.source) || []), sample])
    }
    return [...grouped]
  }, [samples])

  const load = async (event) => {
    try {
      const data = await api.importSample(event.target.value)
      onImage(data.image)
    } catch (error) {
      onError?.(error)
    }
  }

  if (samples.length === 0) return null
  return (
    <select
      className="select sample-select"
      value=""
      onChange={load}
      disabled={disabled}
      aria-label="Images d'exemple"
    >
      <option value="" disabled>Images d'exemple…</option>
      {sources.map(([source, items]) => (
        <optgroup key={source} label={source}>
          {items.map((item) => <option key={item.path} value={item.path}>{item.name}</option>)}
        </optgroup>
      ))}
    </select>
  )
}
