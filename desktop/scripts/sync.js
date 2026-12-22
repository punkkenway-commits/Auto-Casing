// Copies the single-file app (../Well_Data_Manager_3.html) into renderer/index.html for packaging.
const fs = require('fs');
const path = require('path');
const src = path.join(__dirname, '..', '..', 'Well_Data_Manager_3.html');
const dir = path.join(__dirname, '..', 'renderer');
fs.mkdirSync(dir, { recursive: true });
fs.copyFileSync(src, path.join(dir, 'index.html'));
console.log('renderer/index.html updated from', path.relative(process.cwd(), src));
