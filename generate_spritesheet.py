#!/usr/bin/env python3
"""
Generate colored rotary knob spritesheets with all 64 rotation frames.
- All 64 frames cover the full 350° sweep (-175° to +175°)
- No quadrant replication or rotation logic needed in the component

Each frame shows a single indicator dot sitting on the knob radius; rotating the
base artwork produces the per-frame rotations.

Output: 70×4,480px PNG files (vertical stack of 64 frames)
"""

from PIL import Image, ImageDraw
import os

def create_circular_knob(size=70, color=(255, 0, 0)):
    """Create a circular knob with a single radial indicator dot on a transparent bg."""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    
    center = size / 2
    radius = size / 2 - 2
    
    # Draw circular knob body
    bbox = [center - radius, center - radius, center + radius, center + radius]
    draw.ellipse(bbox, fill=color, outline=(255, 255, 255, 200), width=2)
    
    # Draw indicator dot sitting on the radius (starts at 12 o'clock)
    dot_r = 3
    indicator_offset = radius - dot_r - 2  # keep dot fully inside knob edge
    dot_center = (center, center - indicator_offset)
    draw.ellipse([
        dot_center[0] - dot_r, dot_center[1] - dot_r,
        dot_center[0] + dot_r, dot_center[1] + dot_r
    ], fill=(255, 255, 255, 235), outline=(0, 0, 0, 200))
    
    return img

def generate_spritesheet(color_rgb, color_name, output_filename):
    """Generate a 64-frame spritesheet for a single color (full 350° sweep)."""
    
    print(f"\n{'='*60}")
    print(f"Generating {color_name.upper()} knob spritesheet (64 frames)...")
    print(f"{'='*60}")
    
    # Create base circular knob
    size = 70
    base_knob = create_circular_knob(size, color=color_rgb)
    
    # Full 350° sweep: -175° to +175°
    start_angle = -175
    end_angle = 175
    total_range = end_angle - start_angle
    frame_count = 64
    
    # Create spritesheet (70 × 64*70 = 70 × 4480)
    spritesheet = Image.new("RGBA", (size, size * frame_count), (0, 0, 0, 0))
    
    print(f"Rotation range: {start_angle}° to {end_angle}° ({total_range}° total)")
    print(f"Frames: {frame_count} (each frame = {total_range / (frame_count - 1):.2f}°)")
    print()
    
    for i in range(frame_count):
        # Calculate angle for this frame (linear interpolation across full 350° sweep)
        progress = i / (frame_count - 1) if frame_count > 1 else 0
        angle = start_angle + (progress * total_range)
        
        # Rotate frame
        rotated = base_knob.rotate(angle, expand=False, fillcolor=(0, 0, 0, 0))
        
        # Paste into spritesheet
        y_offset = i * size
        spritesheet.paste(rotated, (0, y_offset), rotated)
        
        if i % 8 == 0 or i == frame_count - 1:
            print(f"  Frame {i:2d}: {angle:7.2f}°")
    
    # Save spritesheet
    try:
        output_path = f"art assets/{output_filename}"
        spritesheet.save(output_path, "PNG", quality=95)
        file_size = os.path.getsize(output_path)
        print(f"\nOK - Saved: {output_filename}")
        print(f"  Path: {output_path}")
        print(f"  Size: {spritesheet.size[0]}x{spritesheet.size[1]}px ({file_size / 1024:.1f} KB)")
        return True
    except Exception as e:
        print(f"ERROR saving {output_filename}: {e}")
        return False

# Generate spritesheets for each color (all 64 frames)
colors = [
    ((0, 255, 255), "cyan", "1073_knob_GAIN_cyan_64.png"),
    ((0, 255, 255), "cyan", "1073_knob_OUTPUT_cyan_64.png"),
    ((255, 20, 147), "pink", "1073_knob_LOW_pink_64.png"),
    ((255, 20, 147), "pink", "1073_knob_HIGH_pink_64.png"),
    ((255, 255, 255), "white", "1073_knob_MID_white_64.png"),
]

print("\n" + "="*60)
print("ROTARY KNOB SPRITESHEET GENERATOR (64-FRAME FULL SWEEP)")
print("="*60)
print("Generating colored knobs with full 350° sweep (-175° to +175°)")

success_count = 0
for color_rgb, color_name, filename in colors:
    if generate_spritesheet(color_rgb, color_name, filename):
        success_count += 1

print("\n" + "="*60)
print(f"OK - Generation complete! ({success_count}/{len(colors)} successful)")
print("="*60)
