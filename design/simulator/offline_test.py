from playwright.sync_api import sync_playwright
from pathlib import Path
from PIL import Image,ImageChops
from io import BytesIO
import base64
file=Path('simulator/index.html')
with sync_playwright() as pw:
    browser=pw.chromium.launch(channel='chrome',args=['--no-sandbox'])
    page=browser.new_page(viewport={'width':1100,'height':760},offline=True)
    errors=[]
    page.on('pageerror',lambda e: errors.append(str(e)))
    page.goto(file.resolve().as_uri())
    page.wait_for_function("window.dashReady")
    box=page.locator('#lcd').bounding_box()
    def tap(x,y,ms=120):
        page.mouse.move(box['x']+x*box['width']/800,box['y']+y*box['height']/480)
        page.mouse.down()
        page.wait_for_timeout(ms)
        page.mouse.up()
        page.wait_for_timeout(450)
    def snap(name):
        page.wait_for_timeout(350)
        img=Image.open(BytesIO(base64.b64decode(page.eval_on_selector('#lcd',"c=>c.toDataURL().split(',')[1]")))).convert('RGB')
        img.save(name+'.png')
        assert img.size==(800,480) and len(img.getcolors(1000000))>20
        return img
    def delta(a,b):
        return sum(ImageChops.difference(a,b).convert('L').histogram()[12:])
    page.wait_for_timeout(1100)
    a=snap('dash')
    def compare(name,prev):
        im=snap(name)
        print('CHANGE',name,delta(prev,im),flush=True)
        return im
    b=compare('motion',a)
    tap(400,453)
    t=compare('track',b)
    tap(680,453)
    s=compare('settings',t)
    tap(170,104)
    theme=compare('theme',s)
    assert delta(theme,s)>5000
    tap(72,35)
    tap(170,194)
    d=compare('data',s)
    tap(300,134)
    u=compare('sources',d)
    tap(72,35)
    tap(140,357)
    m=compare('monitor',d)
    tap(72,35)
    tap(130,453)
    page.wait_for_timeout(500)
    a=snap('returned')
    tap(90,102,1200)
    e=compare('editor',a)
    assert delta(a,e)>5000 and delta(t,s)>5000 and delta(s,d)>5000 and delta(b,t)>5000
    page.reload()
    def wait(expr):
        page.wait_for_function(expr,timeout=6000)
    wait('window.dashReady')
    page.eval_on_selector('#slider0', "el=>{el.value=4500;el.dispatchEvent(new Event('input'))}")
    wait('ctl(6)===4500')
    page.click('#alert')
    wait('ctl(10)===1')
    page.reload()
    wait('window.dashReady')
    page.click('#bmw')
    wait('ctl(11) && ctl(7)>10 && ctl(6)>0')
    page.click('#race')
    wait('ctl(8)===33')
    page.click('#pause')
    wait('ctl(6)===-1')
    page.click('#pause')
    wait('ctl(6)>0')
    page.click('#rec')
    wait('ctl(9)')
    page.wait_for_timeout(900)
    page.click('#rec')
    wait('!ctl(9) && window.csv.trim().split("\\n").length>2')
    page.reload()
    wait('window.dashReady && ctl(8)===33 && ctl(11)')
    page.click('#web')
    portal=page.frame_locator('iframe')
    portal.get_by_text('Screens',exact=True).first.click(timeout=5000)
    wait("document.querySelector('iframe').contentWindow.LAYOUT_IMAGES.length===10")
    portal.locator('nav').get_by_text('Display',exact=True).click(timeout=5000)
    portal.locator('label').filter(has_text='Preset').locator('select').first.select_option('1',timeout=5000)
    portal.locator('#save button').click()
    wait('data().theme.preset===1 && data().theme.border===6')
    portal.locator('nav').get_by_text('Logging',exact=True).click()
    portal.get_by_text('Start and stop logging by itself').click()
    portal.locator('label').filter(has_text='Start when').locator('select').select_option('1')
    portal.locator('#save button').click()
    wait('data().logging.combine===1')
    page.click('#close')
    page.reload()
    wait('window.dashReady && data().theme.preset===1 && data().logging.combine===1')
    page.evaluate('()=>{const c=data();c.logging.autoStart=false;apply(c)}')
    tap(680,453)
    tap(170,278)
    snap('logging')
    tap(130,453)
    assert page.evaluate('data(1).layouts.length') == 10
    for i in range(10):
        page.evaluate("""async i=>{
            const c=data();c.layouts.dash=i;
            await portalApi('/api/config',{method:'POST',body:JSON.stringify(c)});
        }""", i)
        wait('data().layouts.dash==='+str(i))
        snap('layout'+str(i))
    page.reload()
    wait('window.dashReady && data().layouts.dash===9')
    assert page.evaluate("""()=>{const c=data();c.shift.max=0;
        try{apply(c);return false}catch(e){return data().shift.max>0}}""")
    print('ERRORS',errors)
    assert not errors
