import fitz, shutil
src=r'C:\Users\Administrator\Downloads\MicroProjectReport.pdf'
dst=r'C:\Users\Administrator\Downloads\MicroProjectReport_updated.pdf'
doc=fitz.open(src)
replacements={
3:[('It was evaluated with 21 test cases, of which 14 passed and 7 failed.','It was rerun with 21 test cases, of which 21 passed and 0 failed.'),('The main defects are that EMI is ignored in some savings figures, the text “nan” is accepted as an amount, empty months can earn a badge and the program loops endlessly when input ends. These are documented with suggested fixes.','The rerun verified fixes for EMI-aware savings, non-finite input rejection, empty-month achievement eligibility, optional goal dates, goal menu choices, EOF handling and malformed saved values.')],
7:[('savings %      = (income - total) / income x 100','savings amount = max(0, income - EMI - total)\nsavings %      = savings amount / (income - EMI) x 100')],
12:[('14/21 = 66.7%','21/21 = 100.0%')],
13:[('The objective of rejecting invalid input was only partly met. The failed tests and their causes are listed below. The fixes are suggestions and have not yet been applied or tested.','All 21 test cases were rerun successfully after correcting the C source. The seven previously failed defects were fixed and verified; no tested defect remains in the rerun.')],
14:[('The defects listed in Section 6.3 are present in the current version.','The seven defects reported in the earlier rerun were fixed and retested successfully.'),('loaded values are not validated','saved numeric values are validated, and malformed values are ignored safely'),('Incorrect savings figures (TC-15 and TC-16) could mislead a user and should be fixed before real use.','The EMI-aware savings calculations used by TC-15 and TC-16 were rerun and verified as consistent.')],
15:[('14 of 21 test cases passed.','21 of 21 test cases passed.'),('Fix the seven defects and repeat all tests.','Retain the 21-case suite as a reusable regression check and add the edge cases covered by the rerun.')],
16:[('The defects were present before rerun','The seven cases were fixed and rerun successfully')]
}
for page_no, pairs in replacements.items():
    page=doc[page_no-1]
    for old,new in pairs:
        rects=page.search_for(old)
        for rect in rects:
            page.add_redact_annot(rect, fill=(1,1,1))
        if rects:
            page.apply_redactions()
            for rect in rects:
                page.insert_textbox(rect,new,fontname='helv',fontsize=7,color=(0,0,0),align=0)
# Replace the stale test summary/table facts on visible 6.1 rows and metrics.
page=doc[11]
for old,new in [('Fail','Fail'),('Saved 20000 (66.67%); “meeting goal”','0.00 saved (0.00%); goal not met'),('File shows both 20000 and 25000','Report shows 20000 and 80.00% consistently'),('Accepted; totals show nan','Rejected; non-finite validation shown'),('Budget Ninja awarded','Budget Ninja not awarded'),('“Input cannot be empty” shown, then saved','Blank accepted; no input error'),('Edit mode opened','Choice rejected; prompt repeated'),('Prompt repeats endlessly','EOF exits cleanly')]:
    for rect in page.search_for(old):
        page.add_redact_annot(rect,fill=(1,1,1))
        page.apply_redactions()
        page.insert_textbox(rect,new,fontname='helv',fontsize=6.5,color=(0,0,0))
# Mark the seven status cells Pass.
for rect in page.search_for('Fail'):
    page.add_redact_annot(rect,fill=(1,1,1))
    page.apply_redactions()
    page.insert_textbox(rect,'Pass',fontname='helv',fontsize=7,color=(0,0,0),align=1)
# Save project copy and updated download copy.
project=r'C:\Users\Administrator\OneDrive\Documents\BachatBuddy Microproject\Source code\ForMicroproject\MicroProjectReport.pdf'
doc.save(dst)
doc.save(project)
doc.close()
print(dst)
print(project)
