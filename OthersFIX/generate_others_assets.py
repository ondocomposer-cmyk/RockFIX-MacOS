import os
from PIL import Image, ImageDraw, ImageFont, ImageFilter

icons_dir = r"F:\RockFIX\OthersFIX\Source\Resources\Icons"
images_dir = r"F:\RockFIX\OthersFIX\Source\Resources\Images"
os.makedirs(icons_dir, exist_ok=True)
os.makedirs(images_dir, exist_ok=True)

def create_piano_icon():
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Shadow
    d.ellipse([30, 195, 226, 245], fill=(0, 0, 0, 90))
    
    # Glossy Grand Piano curved wing body in isometric perspective
    body_pts = [
        (35, 120), (105, 55), (195, 65), (225, 115), 
        (225, 165), (180, 195), (60, 195), (35, 155)
    ]
    d.polygon(body_pts, fill=(24, 26, 32, 255), outline=(55, 62, 75, 255), width=2)
    
    # Top lid open with golden rim
    lid_pts = [
        (40, 115), (110, 48), (200, 58), (170, 105), (70, 115)
    ]
    d.polygon(lid_pts, fill=(35, 38, 48, 255), outline=(212, 175, 55, 220), width=2)
    # Golden prop stick
    d.line([(150, 75), (150, 130)], fill=(230, 195, 80, 255), width=4)
    # Soundboard interior (golden wood)
    interior_pts = [(75, 115), (165, 105), (190, 125), (155, 145), (75, 135)]
    d.polygon(interior_pts, fill=(180, 130, 60, 240), outline=(210, 160, 80, 255), width=1)
    for sx in range(85, 175, 8):
        d.line([(sx, 118), (sx + 10, 138)], fill=(220, 200, 150, 180), width=1)
        
    # Keyboard front bed
    bed_pts = [(45, 150), (185, 150), (180, 185), (40, 185)]
    d.polygon(bed_pts, fill=(15, 17, 20, 255), outline=(70, 80, 95, 255), width=2)
    
    # White keys (3D isometric perspective)
    key_w = 7
    start_x = 48
    end_x = 176
    y_top = 153
    y_bot = 180
    num_keys = int((end_x - start_x) / key_w)
    for i in range(num_keys):
        kx = start_x + i * key_w
        # Key surface
        d.rectangle([kx, y_top, kx + key_w - 2, y_bot], fill=(238, 242, 246, 255), outline=(120, 130, 145, 180))
        # Front lip bevel
        d.rectangle([kx, y_bot - 3, kx + key_w - 2, y_bot], fill=(200, 205, 215, 255))
        
    # Black keys
    black_indices = {1, 2, 4, 5, 6, 8, 9, 11, 12, 13, 15, 16}
    for i in range(num_keys - 1):
        if i in black_indices:
            bx = start_x + i * key_w + 4
            d.rectangle([bx, y_top, bx + 4, y_top + 16], fill=(18, 20, 24, 255), outline=(0, 210, 255, 150))
            d.line([(bx + 1, y_top + 1), (bx + 1, y_top + 15)], fill=(60, 70, 85, 255))
            
    # Red felt strip behind keys
    d.line([(46, y_top - 1), (178, y_top - 1)], fill=(210, 30, 45, 255), width=2)
    # Subtle cyan rim glow
    d.line([(35, 120), (60, 195)], fill=(0, 210, 255, 180), width=2)
    
    return im

def create_organ_icon():
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Shadow
    d.ellipse([30, 200, 226, 245], fill=(0, 0, 0, 90))
    
    # Vintage Rich Walnut Cabinet
    cab_pts = [(40, 90), (216, 90), (220, 210), (36, 210)]
    d.polygon(cab_pts, fill=(90, 48, 25, 255), outline=(140, 85, 45, 255), width=3)
    # Wooden side wings
    d.rectangle([34, 85, 48, 212], fill=(70, 35, 18, 255), outline=(120, 70, 35, 255))
    d.rectangle([208, 85, 222, 212], fill=(70, 35, 18, 255), outline=(120, 70, 35, 255))
    
    # Drawbars & Switch Panel (top console)
    d.rectangle([52, 95, 204, 128], fill=(22, 24, 28, 255), outline=(60, 65, 75, 255), width=2)
    # Drawbar sliders (white, black, brown tips)
    db_colors = [(240, 240, 240), (40, 40, 40), (160, 90, 40), (240, 240, 240), (40, 40, 40), (240, 240, 240), (40, 40, 40), (160, 90, 40), (240, 240, 240)]
    for i, col in enumerate(db_colors):
        dx = 58 + i * 8
        d.line([(dx, 99), (dx, 122)], fill=(120, 125, 135, 255), width=2)
        d.rectangle([dx - 2, 104 + (i % 3) * 4, dx + 2, 112 + (i % 3) * 4], fill=col, outline=(0, 0, 0, 200))
        
    # Amber pilot lamp & rotary switch
    d.ellipse([145, 102, 155, 112], fill=(255, 152, 0, 255), outline=(255, 200, 100, 255))
    d.ellipse([168, 100, 182, 114], fill=(45, 50, 60, 255), outline=(150, 160, 180, 255), width=2)
    d.line([(175, 107), (180, 103)], fill=(0, 210, 255, 255), width=2)
    
    # Upper Manual (Keyboard 1)
    d.rectangle([50, 132, 206, 162], fill=(12, 14, 18, 255))
    # Red felt
    d.line([(50, 133), (206, 133)], fill=(180, 20, 30, 255), width=2)
    for kx in range(52, 202, 6):
        d.rectangle([kx, 135, kx + 4, 158], fill=(235, 230, 215, 255), outline=(160, 155, 140, 150))
    for bx in range(56, 196, 12):
        d.rectangle([bx, 135, bx + 3, 149], fill=(15, 15, 18, 255))
        d.rectangle([bx + 6, 135, bx + 9, 149], fill=(15, 15, 18, 255))
        
    # Lower Manual (Keyboard 2)
    d.rectangle([50, 166, 206, 198], fill=(12, 14, 18, 255))
    d.line([(50, 167), (206, 167)], fill=(180, 20, 30, 255), width=2)
    for kx in range(52, 202, 6):
        d.rectangle([kx, 169, kx + 4, 194], fill=(235, 230, 215, 255), outline=(160, 155, 140, 150))
    for bx in range(56, 196, 12):
        d.rectangle([bx, 169, bx + 3, 183], fill=(15, 15, 18, 255))
        d.rectangle([bx + 6, 169, bx + 9, 183], fill=(15, 15, 18, 255))
        
    # Brass logo badge
    d.rectangle([110, 78, 146, 88], fill=(212, 175, 55, 255), outline=(255, 230, 140, 255))
    return im

def create_strings_icon():
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Shadow
    d.ellipse([40, 195, 216, 240], fill=(0, 0, 0, 80))
    
    # Angled Cello / Violin Body (flamed maple / amber gloss)
    # Lower bouts & waist
    body_pts = [
        (90, 80), (145, 80), (165, 105), (150, 135), 
        (175, 170), (155, 215), (80, 215), (60, 170), 
        (85, 135), (70, 105)
    ]
    d.polygon(body_pts, fill=(168, 86, 32, 255), outline=(225, 140, 65, 255), width=3)
    # Inner wood gradient shading
    d.polygon([(95, 88), (140, 88), (155, 108), (142, 135), (160, 165), (145, 205), (90, 205), (75, 165), (95, 135), (82, 108)],
              fill=(195, 110, 45, 255))
              
    # Purfling outline inlay
    d.polygon(body_pts, outline=(40, 20, 10, 180), width=1)
    
    # Ebony Fingerboard & Neck
    neck_pts = [(110, 35), (126, 35), (124, 155), (112, 155)]
    d.polygon(neck_pts, fill=(20, 22, 26, 255), outline=(70, 75, 85, 255), width=1)
    # Scroll / Pegbox top
    d.ellipse([108, 22, 128, 42], fill=(130, 65, 25, 255), outline=(190, 105, 45, 255), width=2)
    # Pegs
    d.line([(98, 30), (138, 30)], fill=(20, 20, 24, 255), width=3)
    d.line([(100, 38), (136, 38)], fill=(20, 20, 24, 255), width=3)
    
    # Carved F-Holes
    d.arc([88, 140, 104, 180], 70, 280, fill=(25, 12, 5, 255), width=3)
    d.arc([132, 140, 148, 180], 250, 100, fill=(25, 12, 5, 255), width=3)
    
    # Maple Bridge
    bridge_pts = [(108, 162), (128, 162), (126, 172), (110, 172)]
    d.polygon(bridge_pts, fill=(225, 195, 145, 255), outline=(150, 110, 60, 255))
    
    # Ebony Tailpiece
    tail_pts = [(114, 185), (122, 185), (120, 218), (116, 218)]
    d.polygon(tail_pts, fill=(20, 22, 25, 255), outline=(60, 65, 75, 255))
    
    # 4 Silver Strings
    for sx in [113, 116, 120, 123]:
        d.line([(sx, 35), (sx, 210)], fill=(235, 240, 250, 210), width=1)
        
    # Orchestral Bow Crossing at an angle with glowing hair
    bow_pts = [(45, 195), (215, 65)]
    d.line(bow_pts, fill=(130, 40, 20, 255), width=4) # Pernambuco wood
    # Hair with cyan resin glow
    d.line([(43, 199), (213, 69)], fill=(0, 229, 255, 220), width=2)
    # Bow frog & screw (ebony & mother of pearl)
    d.rectangle([42, 190, 56, 205], fill=(25, 27, 32, 255), outline=(212, 175, 55, 255))
    return im

def create_synth_pad_icon():
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Shadow
    d.ellipse([25, 190, 230, 240], fill=(0, 0, 0, 95))
    
    # Sleek High-Tech Synth Console (matte dark graphite)
    body_pts = [(40, 95), (216, 95), (228, 205), (28, 205)]
    d.polygon(body_pts, fill=(24, 28, 35, 255), outline=(48, 58, 72, 255), width=2)
    # Metallic cyan edge bevels
    d.line([(40, 95), (216, 95)], fill=(0, 210, 255, 200), width=2)
    d.line([(28, 205), (228, 205)], fill=(0, 210, 255, 120), width=1)
    
    # Ambient OLED Display Screen (Waveform Pad View)
    d.rectangle([50, 105, 140, 145], fill=(10, 14, 20, 255), outline=(0, 210, 255, 180), width=1)
    # Sine/Pad ambient waveforms on screen
    wave_pts = [(55, 125), (70, 115), (85, 135), (105, 112), (120, 138), (135, 125)]
    for w_i in range(len(wave_pts) - 1):
        d.line([wave_pts[w_i], wave_pts[w_i + 1]], fill=(0, 229, 255, 255), width=2)
        d.line([(wave_pts[w_i][0], wave_pts[w_i][1] + 4), (wave_pts[w_i + 1][0], wave_pts[w_i + 1][1] + 4)], fill=(168, 85, 247, 180), width=1)
        
    # 4x2 Glowing Silicone Matrix Pads (Warm Amber & Cyan Glow)
    for row in range(2):
        for col in range(4):
            px = 150 + col * 16
            py = 108 + row * 18
            pad_col = (0, 229, 255, 240) if (col + row) % 2 == 0 else (255, 152, 0, 240)
            d.rounded_rectangle([px, py, px + 12, py + 14], radius=2, fill=pad_col, outline=(255, 255, 255, 160))
            
    # Keyboard section below
    d.rectangle([38, 155, 218, 198], fill=(14, 16, 20, 255))
    d.line([(38, 155), (218, 155)], fill=(0, 210, 255, 220), width=2)
    # White keys
    for kx in range(42, 214, 7):
        d.rectangle([kx, 158, kx + 5, 194], fill=(235, 240, 248, 255), outline=(130, 140, 155, 160))
    # Black keys
    black_pat = {0, 1, 3, 4, 5, 7, 8, 10, 11, 12, 14, 15, 17, 18, 20, 21, 22}
    k_idx = 0
    for kx in range(42, 210, 7):
        if k_idx in black_pat:
            d.rectangle([kx + 4, 158, kx + 7, 180], fill=(16, 18, 22, 255), outline=(0, 210, 255, 100))
        k_idx += 1
    return im

def create_synth_lead_icon():
    im = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Shadow
    d.ellipse([25, 195, 230, 242], fill=(0, 0, 0, 95))
    
    # Angled Analog Synthesizer with Red Wood Side Panels (Moog / Prophet style)
    d.polygon([(30, 110), (52, 90), (52, 198), (30, 208)], fill=(120, 35, 18, 255), outline=(170, 60, 30, 255), width=2)
    d.polygon([(204, 90), (226, 110), (226, 208), (204, 198)], fill=(120, 35, 18, 255), outline=(170, 60, 30, 255), width=2)
    
    # Main brushed metal chassis
    d.polygon([(52, 90), (204, 90), (204, 198), (52, 198)], fill=(22, 26, 32, 255), outline=(50, 60, 75, 255), width=2)
    
    # Rotary knobs panel (analog filters, resonance, oscillators)
    for col in range(6):
        kx = 64 + col * 15
        d.ellipse([kx, 98, kx + 10, 108], fill=(38, 44, 55, 255), outline=(180, 195, 215, 255), width=1)
        d.line([(kx + 5, 103), (kx + 8, 99)], fill=(0, 229, 255, 255), width=2)
        
    for col in range(6):
        kx = 64 + col * 15
        d.ellipse([kx, 114, kx + 10, 124], fill=(38, 44, 55, 255), outline=(255, 152, 0, 255), width=1)
        d.line([(kx + 5, 119), (kx + 3, 115)], fill=(255, 152, 0, 255), width=2)
        
    # Pitch & Mod Wheels on left
    d.rectangle([165, 96, 178, 124], fill=(12, 14, 18, 255), outline=(55, 65, 80, 255))
    d.rectangle([168, 102, 175, 118], fill=(50, 55, 65, 255), outline=(0, 229, 255, 200))
    d.line([(168, 110), (175, 110)], fill=(0, 229, 255, 255), width=2)
    
    d.rectangle([184, 96, 197, 124], fill=(12, 14, 18, 255), outline=(55, 65, 80, 255))
    d.rectangle([187, 106, 194, 122], fill=(50, 55, 65, 255), outline=(255, 152, 0, 200))
    d.line([(187, 114), (194, 114)], fill=(255, 152, 0, 255), width=2)
    
    # 2.5 Octave Lead Keyboard
    d.rectangle([56, 136, 200, 192], fill=(12, 14, 18, 255))
    # Red velvet strip
    d.line([(56, 137), (200, 137)], fill=(210, 25, 40, 255), width=2)
    for kx in range(60, 196, 8):
        d.rectangle([kx, 139, kx + 6, 188], fill=(240, 244, 250, 255), outline=(130, 140, 155, 150))
    black_lead = {0, 1, 3, 4, 5, 7, 8, 10, 11, 12, 14, 15}
    l_idx = 0
    for kx in range(60, 190, 8):
        if l_idx in black_lead:
            d.rectangle([kx + 5, 139, kx + 8, 168], fill=(15, 16, 20, 255), outline=(0, 229, 255, 150))
        l_idx += 1
        
    return im

def create_logo_image():
    # 622 x 205 RGBA
    im = Image.new("RGBA", (622, 205), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    
    # Load fonts or fallback
    try:
        font_large = ImageFont.truetype("arialbd.ttf", 94)
        font_sub = ImageFont.truetype("arialbd.ttf", 26)
    except:
        font_large = ImageFont.load_default()
        font_sub = ImageFont.load_default()
        
    # Draw "Others" in metallic chrome
    text_others = "Others"
    text_fix = "FIX"
    
    # Drop shadow
    d.text((23, 33), text_others, font=font_large, fill=(0, 0, 0, 180))
    d.text((363, 33), text_fix, font=font_large, fill=(0, 0, 0, 180))
    
    # Metallic chrome gradient layers for "Others"
    d.text((20, 30), text_others, font=font_large, fill=(210, 220, 235, 255))
    d.text((20, 28), text_others, font=font_large, fill=(245, 250, 255, 255))
    
    # Neon Cyan for "FIX"
    # Outer glow
    for off in [4, 3, 2, 1]:
        d.text((360 - off, 30), text_fix, font=font_large, fill=(0, 210, 255, 60))
        d.text((360 + off, 30), text_fix, font=font_large, fill=(0, 210, 255, 60))
        d.text((360, 30 - off), text_fix, font=font_large, fill=(0, 210, 255, 60))
        d.text((360, 30 + off), text_fix, font=font_large, fill=(0, 210, 255, 60))
        
    d.text((360, 30), text_fix, font=font_large, fill=(0, 229, 255, 255))
    d.text((360, 28), text_fix, font=font_large, fill=(210, 250, 255, 255))
    
    # Subtitle: ASANOV-SOUND.RU with silver letter-spacing
    sub_text = "ASANOV-SOUND.RU"
    cur_x = 24
    for ch in sub_text:
        d.text((cur_x + 1, 141), ch, font=font_sub, fill=(0, 0, 0, 180))
        d.text((cur_x, 140), ch, font=font_sub, fill=(180, 195, 210, 255))
        cur_x += 28
        
    # Accent cyan divider line
    d.line([(24, 134), (490, 134)], fill=(0, 210, 255, 200), width=3)
    return im

# Generate and save all images
piano_im = create_piano_icon()
piano_im.save(os.path.join(icons_dir, "piano.png"))

organ_im = create_organ_icon()
organ_im.save(os.path.join(icons_dir, "organ.png"))

strings_im = create_strings_icon()
strings_im.save(os.path.join(icons_dir, "strings.png"))

synth_pad_im = create_synth_pad_icon()
synth_pad_im.save(os.path.join(icons_dir, "synth_pad.png"))

synth_lead_im = create_synth_lead_icon()
synth_lead_im.save(os.path.join(icons_dir, "synth_lead.png"))

logo_im = create_logo_image()
logo_im.save(os.path.join(images_dir, "othersfix_logo.png"))

print("Assets successfully generated!")
