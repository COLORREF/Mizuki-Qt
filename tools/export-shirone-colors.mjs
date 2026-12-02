import {resolveScheme} from '../reference/Shirone/src/utils/mc-utils.ts';
import {writeFileSync} from 'node:fs';
const schemes = Array.from({length:360},(_,hue)=>({light:resolveScheme(hue,false,'tonalSpot','2025'),dark:resolveScheme(hue,true,'tonalSpot','2025')}));
writeFileSync(new URL('../resource/Profiles/Palette/ShironeSchemes.json', import.meta.url),JSON.stringify({source:'Shirone 97d6280 / material-color-utilities / tonalSpot / 2025',schemes}));
