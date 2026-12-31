import React, { useRef, useState } from 'react'
import { api } from '../services/api'
import { imageIds } from '../services/params'
import { SampleSelect } from './ImageUploader'

export const PIPELINE_INPUT = '@input'

/**
 * Choix d'une ou plusieurs images pour un paramètre `image` / `image_list`.
 * La valeur est un identifiant (`img_…`) ou une liste d'identifiants.
 */
export default function ImagePicker({
  id, value, multiple = false, images, input, onChange, onImage, onError, disabled,
  allowPipelineInput = false,
}) {
  const fileRef = useRef(null)
  const [uploading, setUploading] = useState(false)
  const selected = imageIds(value)

  const pick = (imageId) => {
    if (!multiple) onChange(selected.includes(imageId) ? '' : imageId)
    else if (selected.includes(imageId)) onChange(selected.filter((item) => item !== imageId))
    else onChange([...selected, imageId])
  }

  const add = (added) => {
    const ids = added.map((image) => image.id)
    onChange(multiple ? [...new Set([...selected, ...ids])] : ids[0])
  }

  const upload = async (event) => {
    const files = Array.from(event.target.files || [])
    event.target.value = ''
    if (files.length === 0) return
    setUploading(true)
    const added = []
    try {
      for (const file of files) {
        const data = await api.uploadImage(file)
        onImage?.(data.image)
        added.push(data.image)
      }
    } catch (error) {
      onError?.(error)
    } finally {
      if (added.length > 0) add(added)
      setUploading(false)
    }
  }

  const chosen = selected.map((imageId) => images.find((image) => image.id === imageId))
  const problems = input
    ? [...new Set(chosen.filter(Boolean).map((image) => mismatch(image, input)).filter(Boolean))]
    : []

  return (
    <div className="picker" id={id}>
      <div className="picker-grid">
        {allowPipelineInput && (
          <button
            type="button"
            className={`compare-pick picker-origin${selected.includes(PIPELINE_INPUT) ? ' selected' : ''}`}
            aria-pressed={selected.includes(PIPELINE_INPUT)}
            onClick={() => pick(PIPELINE_INPUT)}
            disabled={disabled}
          >
            Image de départ du pipeline
          </button>
        )}
        {images.map((image) => {
          const active = selected.includes(image.id)
          const reason = input && mismatch(image, input)
          return (
            <button
              type="button"
              key={image.id}
              className={`compare-pick${active ? ' selected' : ''}${reason ? ' mismatch' : ''}`}
              aria-pressed={active}
              onClick={() => pick(image.id)}
              disabled={disabled}
              title={reason || `${image.filename}, ${image.width}×${image.height}`}
            >
              <img src={api.imagePreviewUrl(image.id)} alt="" loading="lazy" />
              <span className="compare-pick-name">{image.filename}</span>
              {active && (
                <span className="compare-pick-check">
                  {multiple ? selected.indexOf(image.id) + 1 : '✓'}
                </span>
              )}
            </button>
          )
        })}
      </div>
      <div className="row">
        <input
          ref={fileRef}
          type="file"
          hidden
          multiple={multiple}
          accept=".png,.jpg,.jpeg,.pgm,.ppm,.pnm"
          onChange={upload}
        />
        <button
          type="button"
          className="btn btn-sm"
          onClick={() => fileRef.current?.click()}
          disabled={disabled || uploading}
        >
          {uploading ? 'Import en cours…' : multiple ? 'Importer des images' : 'Importer une image'}
        </button>
        <SampleSelect
          disabled={disabled}
          onImage={(image) => { onImage?.(image); add([image]) }}
          onError={onError}
        />
        <span className="small muted">
          {multiple ? `${selected.length} image${selected.length > 1 ? 's' : ''} choisie${selected.length > 1 ? 's' : ''}`
            : selected.length === 0 && 'Aucune image choisie'}
        </span>
      </div>
      {problems.map((problem) => <p key={problem} className="small text-warn">{problem}</p>)}
    </div>
  )
}

/** Différence de format avec l'image d'entrée, ou `null`. */
function mismatch(image, input) {
  if (image.width !== input.width || image.height !== input.height) {
    return `${image.filename} mesure ${image.width}×${image.height}, l'entrée ${input.width}×${input.height}.`
  }
  if (image.channels !== input.channels) {
    return `${image.filename} est ${image.channels === 3 ? 'en couleur' : 'en gris'}, pas l'entrée.`
  }
  return null
}
