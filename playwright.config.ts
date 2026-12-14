import {defineConfig} from '@playwright/test'
export default defineConfig({testMatch:'**/*.spec.ts',webServer:{command:'npm start',url:'http://localhost:3000'},use:{baseURL:'http://localhost:3000'}})
