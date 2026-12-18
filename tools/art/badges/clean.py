"""Last step after cut.py and fix.py: keeps the alpha of the sharp cut only where the first,
low-resolution cut (day_N.png at 192x144, run with SC=1.3 and the old fix) had the badge, which
removes the shadow strokes of the source sheet under the stars."""
from PIL import Image
import numpy as np
from scipy import ndimage
for d in range(1, 31):
    a = np.array(Image.open(f'hd/day_{d}.png')).astype(np.float32)
    old = np.array(Image.open(f'day_{d}.png').resize((384, 288), Image.BILINEAR))[..., 3]
    m = ndimage.binary_dilation(old > 90, iterations=2)
    m = ndimage.gaussian_filter(m.astype(np.float32), 0.8)
    a[..., 3] *= np.clip(m * 1.3, 0, 1)
    a[..., 3][a[..., 3] < 6] = 0
    Image.fromarray(a.astype(np.uint8), 'RGBA').save(f'hd/day_{d}.png')
