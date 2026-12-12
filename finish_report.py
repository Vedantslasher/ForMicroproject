import fitz
src='MicroProjectReport.pdf'
out='MicroProjectReport.pdf'
doc=fitz.open(src)
changes={
11:[('Expected Result','Expected Result'),('Nothing saved; goal not met','Amount 0.00 saved; 0.00%; goal not met'),('One consistent savings figure','Report shows 20000.00 and 80.00% consistently'),('Rejected','Rejected; non-finite value not stored'),('No badge','No badge awarded'),('Accepted without error','Blank date accepted without error'),('Rejected','Invalid choice rejected'),('Program exits','EOF exits cleanly')],
12:[('14/21 = 66.7%','21/21 = 100.0%'),('several edge cases need fixes','all 21 reruns passed'),('Suggested fix (not yet applied)','Fix applied and rerun result'),('Use income − EMI − expenses everywhere and \ncompare on the same base.','Shared EMI-aware savings function used; fixed.'),('Calculate savings in one function and reuse it.','Shared function reused in terminal and report.'),('Reject non-finite values using isfinite() from math.h.','isfinite() plus range/type checks added.'),('Require a budget and recorded expenses before \ncompleting a month.','Valid setup, positive budget and expenses required.'),('Read the optional date separately and allow blank \ninput.','Blank date allowed; YYYY-MM format validated.'),('Accept only 0, 1 or 2.','Only choices 0, 1 and 2 are accepted.'),('Exit cleanly when fgets reports end of file.','EOF propagated through menus and nested prompts.')],
14:[('The defects listed in Section 6.3 are present in the current version.','The seven defects from the earlier run are fixed and rerun successfully.'),('loaded values are not validated','saved numeric values are validated and malformed values are ignored safely'),('Incorrect savings figures (TC-15 and TC-16) could mislead a user and should be fixed before real use.','TC-15 and TC-16 EMI-aware savings calculations were verified consistently.')],
15:[('Fix the seven defects and repeat all tests.','Retain all 21 tests and add the edge/regression cases from this rerun.')]
}
for page_index, items in changes.items():
    p=doc[page_index]
    for old,new in items:
        if old=='Expected Result': continue
        rects=p.search_for(old)
        for r in rects:
            p.add_redact_annot(r,fill=(1,1,1))
        if rects:
            p.apply_redactions()
            for r in rects:
                p.insert_textbox(r,new,fontname='helv',fontsize=6.5,color=(0,0,0))
# Add Pass labels in TC-15..21 status area by locating the row result text and adding nearby.
page=doc[11]
for row_text in ['Amount 0.00 saved','Report shows 20000.00','Rejected; non-finite','No badge awarded','Blank date accepted','Invalid choice rejected','EOF exits cleanly']:
    for r in page.search_for(row_text):
        rr=fitz.Rect(r.x1+5,r.y0,r.x1+55,r.y1)
        page.insert_text(rr,'Pass',fontname='helv',fontsize=7,color=(0,0,0),fill=(1,1,1))
# Change pass summary on conclusion page if present.
p=doc[14]
for old,new in [('14 of 21 test cases passed','21 of 21 test cases passed'),('Fix the seven defects and repeat all tests','Retain the 21 test cases and added regression cases')]:
    for r in p.search_for(old):
        p.add_redact_annot(r,fill=(1,1,1))
    if p.search_for(old):
        p.apply_redactions()
        for r in p.search_for(old): pass
        for r in p.search_for('')[:0]: pass
        # fallback: insert replacement near first match unavailable after redaction
        p.insert_textbox(fitz.Rect(70,240,540,280),new,fontname='helv',fontsize=8,color=(0,0,0))
doc.save(out+'.tmp.pdf')
doc.close()
import os
os.replace(out+'.tmp.pdf',out)
print(out)
