import subprocess, pathlib
p=pathlib.Path.cwd(); exe=p/'expense_tracker.exe'; save=p/'expense_tracker.txt'; report=p/'expense_report.txt'

def clean():
    for f in ('expense_tracker.txt','expense_report.txt','recommendations.txt'):
        (p/f).unlink(missing_ok=True)
def run(s,keep=False):
    if not keep: clean()
    r=subprocess.run([str(exe)],input=s,text=True,capture_output=True,cwd=p,timeout=10)
    return r.stdout+r.stderr

results=[]
def add(i,name,out,check): results.append((i,name,check(out)))

add('TC-01','No save',run('11\n'),lambda x:'No save file found' in x)
add('TC-02','Setup',run('1\n30000\n5000\n1\n20\n15000\nn\n11\n'),lambda x:'25000.00 after EMI' in x)
add('TC-03','First expense',run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n2000\n11\n'),lambda x:'13.3%' in x and 'BADGE EARNED: First Expense' in x)
add('TC-04','Four expenses',run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n5000\n2\n2\n2000\n2\n3\n4000\n2\n4\n1500\n3\n11\n'),lambda x:'12500.00' in x and '83.3%' in x)
add('TC-05','Over budget',run('1\n30000\n5000\n1\n20\n10000\nn\n2\n1\n12000\n11\n'),lambda x:'120.0%' in x and 'budget exceeded' in x)
add('TC-06','Invalid input',run('abc\n15\n11\n'),lambda x:'whole number only' in x)
add('TC-07','EMI above income',run('1\n10000\n12000\n11\n'),lambda x:'EMI is higher than income' in x)
add('TC-08','Allocation rejected',run('1\n30000\n5000\n1\n20\n15000\ny\n5000\n5000\n5000\n5000\n5000\n5000\n11\n'),lambda x:'No allocation was saved' in x)
add('TC-09','Allocation saved',run('1\n30000\n5000\n1\n20\n15000\ny\n4000\n3000\n3000\n3000\n3000\n3000\ny\n11\n'),lambda x:'Allocation plan saved' in x)
add('TC-10','Month validation',run('4\n2026-12\ny\n4\n2026-12\ny\n4\n2026-13\ny\n11\n'),lambda x:'Month 2026-12 confirmed complete' in x and 'Invalid month label' in x)
# Persistence setup and restart
run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n750\n11\n')
add('TC-11','Persistence',run_keep if False else run('3\n11\n'),lambda x: False)
# fix TC-11 by keep running
out=run('3\n11\n',keep=True)
results[-1]=('TC-11','Persistence', '750.00' in out)
add('TC-12','Projection',run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n5000\n6\n11\n'),lambda x:'Rs. 20000.00' in x and 'Rs. 120000.00' in x)
add('TC-13','Leaderboard',run('7\n11\n'),lambda x:'Sample: Maya' in x)
add('TC-14','Reminder',run('9\n1\n1\n11\n'),lambda x:'Reminder preference saved' in x)
add('TC-15','EMI savings',run('1\n30000\n20000\n1\n50\n5000\nn\n2\n1\n10000\n3\n11\n'),lambda x:'Amount Saved         Rs. 0.00' in x and '0.00%' in x)
add('TC-16','Saved report',run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n5000\n10\n11\n'),lambda x: 'Estimated savings: Rs. 20000.00' in report.read_text() and 'Savings percentage: 80.00%' in report.read_text())
for v in ('nan','inf','-inf'):
    add('TC-17-'+v,'Non-finite '+v,run('1\n30000\n5000\n1\n20\n15000\nn\n2\n1\n'+v+'\n0\n11\n'),lambda x:'valid number' in x)
add('TC-18','Empty month',run('4\n2026-01\ny\n4\n2026-02\ny\n4\n2026-03\ny\n4\n2026-04\ny\n4\n2026-05\ny\n4\n2026-06\ny\n5\n11\n'),lambda x:'Budget Ninja: 0 / 6' in x and 'BUDGET Ninja: EARNED' not in x)
add('TC-19','Blank date',run('8\n1\nLaptop\n40000\n\n11\n'),lambda x:'Savings goal saved' in x and 'Input cannot be empty' not in x)
out=run('8\n1\nLaptop\n40000\n2026-13\n2026-10\n11\n'); add('TC-19-valid','Valid date',out,lambda x:'Invalid target date' in x and 'Savings goal saved' in x)
add('TC-20','Goal menu',run('8\n7\n0\n11\n'),lambda x:'Invalid choice' in x)
add('TC-21-main','EOF main',run(''),lambda x:'End of input received' in x)
add('TC-21-nested','EOF nested',run('8\n'),lambda x:'End of input received' in x)
clean(); (p/'expense_tracker.txt').write_text('VERSION=2\nINCOME=nan\nEMI=inf\nBUDGET=-50\nEXPENSE=0,nan\nGOAL_TARGET=-1\nMONTH=2026-12,nan,5000,15000,nan,50,1\n'); add('REG-load','Malformed save',run('',keep=True),lambda x:'Warning:' in x)

passes=sum(r[2] for r in results)
print(*results,sep='\n'); print('PASS',passes,'FAIL',len(results)-passes,'TOTAL',len(results),'RATE',f'{passes*100/len(results):.1f}%')
