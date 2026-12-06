"""Express a frozen pre-local-register lifted body in the current emitter ABI."""
import re


def update_archived_body(body, entry):
    marker = f'    RECOMP_ENTER(0x{entry:08X}u);\n'
    if body.count(marker) != 1 or not body.endswith('\n}'):
        raise ValueError(f'Unexpected archived body layout at {entry:08X}')
    body = body.replace(marker, marker + '    RECOMP_REGS_LOCALS\n')
    body = re.sub(r'\breturn;', 'RECOMP_RETURN();', body)
    return body[:-1] + '    RECOMP_REGS_OUT();\n}'
