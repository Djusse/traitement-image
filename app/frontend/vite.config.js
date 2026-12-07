import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'

// Le frontend appelle toujours /api/... ; en développement, Vite proxifie
// ces requêtes vers le backend Flask (port 5000).
export default defineConfig({
  plugins: [react()],
  server: {
    port: 3000,
    proxy: {
      '/api': {
        target: process.env.VITE_API_TARGET || 'http://127.0.0.1:5000',
        changeOrigin: true,
      },
    },
  },
  preview: { port: 3000 },
  build: {
    outDir: 'dist',
    sourcemap: false,
    chunkSizeWarningLimit: 900,
  },
})
