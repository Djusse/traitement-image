/** Helpers partagés autour des paramètres du manifeste. */

/**
 * Construit l'objet de paramètres par défaut d'un algorithme.
 * Les valeurs par défaut du manifeste priment ; sinon on déduit du type.
 */
export function defaultParams(algorithm) {
  const result = {}
  for (const param of algorithm?.params || []) {
    if (param.default !== undefined && param.default !== null) {
      result[param.name] = param.default
    } else if (param.type === 'enum') {
      result[param.name] = param.values?.[0] ?? ''
    } else if (param.type === 'bool') {
      result[param.name] = false
    } else if (param.type === 'int' || param.type === 'float') {
      result[param.name] = param.min ?? 0
    } else if (param.type === 'string') {
      result[param.name] = ''
    }
  }
  return result
}

/** Identifiants d'images contenus dans une valeur de paramètre. */
export function imageIds(value) {
  if (Array.isArray(value)) return value
  return String(value || '').split(',').filter(Boolean)
}

const isImageParam = (param) => param.type === 'image' || param.type === 'image_list'

/** Libellés des images obligatoires qui restent à choisir. */
export function missingImages(algorithm, params) {
  return (algorithm?.params || [])
    .filter((param) => isImageParam(param) && imageIds(params?.[param.name]).length === 0)
    .map((param) => param.label || param.name)
}

/** Images passées en paramètre : `[{ id, label }]`. */
export function referencedImages(algorithm, params) {
  return (algorithm?.params || []).filter(isImageParam).flatMap((param) =>
    imageIds(params?.[param.name]).map((id) => ({ id, label: param.label || param.name })))
}

/**
 * Passe d'un algorithme à l'autre en gardant les images déjà choisies
 * (pratique pour essayer ET, OU, XOR… sur le même couple d'images).
 */
export function carryImages(next, previous, params) {
  const result = defaultParams(next)
  const known = new Map((previous?.params || []).map((param) => [param.name, param]))
  for (const param of next?.params || []) {
    if (isImageParam(param) && known.get(param.name)?.type === param.type && params[param.name]) {
      result[param.name] = params[param.name]
    }
  }
  return result
}

/** Résumé lisible : `bits=4, factor=2` (ou `—`). */
export function formatParams(params) {
  const entries = Object.entries(params || {})
  if (entries.length === 0) return '—'
  return entries.map(([key, value]) => `${key}=${value}`).join(', ')
}

/** Retrouve un algorithme dans les groupes renvoyés par `/api/algorithms`. */
export function findAlgorithm(groups, algorithmId) {
  for (const group of groups || []) {
    const found = (group.algorithms || []).find((algo) => algo.id === algorithmId)
    if (found) return { ...found, group: group.id, group_label: group.label }
  }
  return null
}

/** Tous les algorithmes disponibles, à plat. */
export function flatAlgorithms(groups) {
  return (groups || []).flatMap((group) =>
    (group.algorithms || [])
      .filter((algo) => group.available)
      .map((algo) => ({ ...algo, group: group.id, group_label: group.label })),
  )
}
