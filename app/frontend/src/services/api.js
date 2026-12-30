/**
 * Client HTTP de l'API Flask.
 * Toutes les URLs sont relatives (`/api/...`) : en dev, Vite proxifie.
 */

const API_BASE = import.meta.env.VITE_API_BASE || '/api'

class ApiError extends Error {
  constructor(message, { status = 0, code = 'network', details = null } = {}) {
    super(message)
    this.name = 'ApiError'
    this.status = status
    this.code = code
    this.details = details
  }

  /** Liste d'erreurs de validation, ou message unique. */
  get messages() {
    if (Array.isArray(this.details)) return this.details
    if (Array.isArray(this.details?.errors)) return this.details.errors
    if (this.details?.stderr) {
      return [this.message, ...String(this.details.stderr).split('\n').filter(Boolean)]
    }
    return [this.message]
  }
}

async function request(path, options = {}) {
  let response
  try {
    response = await fetch(`${API_BASE}${path}`, {
      headers: options.body instanceof FormData
        ? undefined
        : { 'Content-Type': 'application/json', ...(options.headers || {}) },
      ...options,
    })
  } catch (error) {
    throw new ApiError(
      'Serveur injoignable — le backend Flask est-il lancé sur le port 5000 ?',
      { code: 'unreachable' },
    )
  }

  const contentType = response.headers.get('content-type') || ''
  const payload = contentType.includes('application/json')
    ? await response.json().catch(() => null)
    : await response.text().catch(() => '')

  if (!response.ok) {
    const message = (payload && (payload.error || payload.message))
      || `Erreur HTTP ${response.status}`
    throw new ApiError(message, {
      status: response.status,
      code: payload?.code || 'http_error',
      details: payload?.details ?? payload,
    })
  }
  return payload
}

export const api = {
  // ------------------------------------------------------------------ système
  health: () => request('/health'),
  registry: () => request('/registry'),
  refreshRegistry: () => request('/registry/refresh', { method: 'POST' }),
  stats: () => request('/stats'),

  // -------------------------------------------------------------- algorithmes
  algorithms: () => request('/algorithms'),
  algorithm: (id) => request(`/algorithms/${encodeURIComponent(id)}`),

  // ------------------------------------------------------------------ images
  images: (limit = 30) => request(`/images?limit=${limit}`),
  image: (id) => request(`/images/${id}`),
  async uploadImage(file) {
    const form = new FormData()
    form.append('file', file)
    return request('/images/upload', { method: 'POST', body: form })
  },
  deleteImage: (id) => request(`/images/${id}`, { method: 'DELETE' }),
  samples: () => request('/samples'),
  importSample: (path) =>
    request('/samples/import', { method: 'POST', body: JSON.stringify({ path }) }),
  imagePreviewUrl: (id) => `${API_BASE}/images/${id}/preview`,
  imageDownloadUrl: (id) => `${API_BASE}/images/${id}/download`,
  imageOriginalUrl: (id) => `${API_BASE}/images/${id}/original`,

  // --------------------------------------------------------------- exécution
  execute: ({ imageId, algorithmId, params }) =>
    request('/execute', {
      method: 'POST',
      body: JSON.stringify({ image_id: imageId, algorithm_id: algorithmId, params }),
    }),
  executeBatch: ({ imageIds, algorithmId, params }) =>
    request('/execute/batch', {
      method: 'POST',
      body: JSON.stringify({ image_ids: imageIds, algorithm_id: algorithmId, params }),
    }),

  resultUrl: (runId, filename) => `${API_BASE}/results/${runId}/${filename}`,
  resultZipUrl: (runId) => `${API_BASE}/results/${runId}/download.zip`,

  // -------------------------------------------------------------------- lots
  lots: () => request('/lots'),
  runLot: (lot, action) =>
    request(`/lots/${lot.toLowerCase()}/${action}`, { method: 'POST' }),

  // --------------------------------------------------------------- historique
  history: (limit = 30, offset = 0) => request(`/history?limit=${limit}&offset=${offset}`),
  historyItem: (id) => request(`/history/${id}`),
  deleteHistoryItem: (id) => request(`/history/${id}`, { method: 'DELETE' }),
  clearHistory: () => request('/history', { method: 'DELETE' }),
  reportUrl: () => `${API_BASE}/report`,

  // ---------------------------------------------------------------- pipelines
  pipelines: () => request('/pipelines'),
  createPipeline: ({ name, description, steps }) =>
    request('/pipelines', {
      method: 'POST',
      body: JSON.stringify({ name, description, steps }),
    }),
  deletePipeline: (id) => request(`/pipelines/${id}`, { method: 'DELETE' }),
  runPipeline: ({ imageId, steps, pipelineId }) =>
    request('/pipelines/run', {
      method: 'POST',
      body: JSON.stringify({ image_id: imageId, steps, pipeline_id: pipelineId }),
    }),
}

export { ApiError }
export default api
