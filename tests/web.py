import asyncio, sys
from playwright.async_api import async_playwright
async def main():
    async with async_playwright() as p:
        b=await p.chromium.launch(executable_path='/usr/bin/google-chrome',args=['--autoplay-policy=no-user-gesture-required','--no-sandbox'])
        pg=await b.new_page(viewport={'width':1180,'height':1000}); err=[]
        pg.on('pageerror',lambda e:err.append(str(e))); pg.on('console',lambda m:err.append(m.text) if m.type=='error' else None)
        await pg.goto(sys.argv[1]); await pg.click('#power'); await pg.wait_for_timeout(3500)
        print('presets',await pg.eval_on_selector_all('#plist button:not(:disabled)','e=>e.length'))
        await pg.evaluate("window.pk=0; const a=ctx.createAnalyser(); (node.connect?node:node.keep).connect(a); const f=new Float32Array(2048); setInterval(()=>{a.getFloatTimeDomainData(f); window.pk=Math.max(...f.map(Math.abs))},50)")
        for k in 'qer': (await pg.keyboard.press(k), await pg.wait_for_timeout(120))
        await pg.wait_for_timeout(3000); print('picco con HOLD 1,3,4:',await pg.evaluate('pk'))
        await pg.screenshot(path='/tmp/web1.png')
        await pg.click('#plist li:nth-child(5) button'); await pg.wait_for_timeout(800); print('cur',await pg.evaluate('cur'))
        # salva: SAVE, dado, posto 20, SAVE; poi il preset e' nella lista e resta dopo ricarica
        await pg.click('text=SAVE >> nth=0'); await pg.evaluate("send({type:'enc',id:6,d:1})"); 
        for i in range(15): await pg.evaluate("send({type:'enc',id:6,d:1})"); await pg.wait_for_timeout(40)
        await pg.evaluate("send({type:'enc',id:4,d:1})"); await pg.wait_for_timeout(200); await pg.click('text=SAVE >> nth=0'); await pg.wait_for_timeout(4500)
        print([ (await pg.eval_on_selector_all('#plist button:not(.empty)','e=>e.map(x=>x.textContent)'))[-1], await pg.evaluate('cur')])
        await pg.click('#install'); await pg.wait_for_timeout(500); print('install:',await pg.inner_text('#installNote'))
        await pg.reload(); await pg.click('#power'); await pg.wait_for_timeout(3000)
        print('dopo ricarica', (await pg.eval_on_selector_all('#plist button:not(.empty)','e=>e.map(x=>x.textContent)'))[-1], await pg.evaluate('cur'))
        # file: salva e riapri
        async with pg.expect_download() as d: await pg.click('#pSave')
        f=await (await d.value).path(); pg.on('dialog',lambda x:asyncio.ensure_future(x.accept())); await pg.set_input_files('#pFile',f); await pg.wait_for_timeout(500); print(await pg.inner_text('#pNote'))
        await pg.screenshot(path='/tmp/web2.png',full_page=True)
        await pg.set_viewport_size({'width':390,'height':900}); await pg.wait_for_timeout(300); print('overflow mobile',await pg.evaluate('document.documentElement.scrollWidth')); await pg.screenshot(path='/tmp/web3.png')
        print('errori',err)
asyncio.run(main())
